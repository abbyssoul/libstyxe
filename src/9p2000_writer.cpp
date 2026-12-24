/*
*  Copyright 2018 Ivan Ryabov
*
*  Licensed under the Apache License, Version 2.0 (the "License");
*  you may not use this file except in compliance with the License.
*  You may obtain a copy of the License at
*
*      http://www.apache.org/licenses/LICENSE-2.0
*
*  Unless required by applicable law or agreed to in writing, software
*  distributed under the License is distributed on an "AS IS" BASIS,
*  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
*  See the License for the specific language governing permissions and
*  limitations under the License.
*/

#include "styxe/9p2000.hpp"
#include "styxe/encoder.hpp"

#include "stat_helper.hpp"


using namespace Solace;
using namespace styxe;


namespace {

template <typename Prefix, typename Message, typename... Fields>
styxe::Result<Prefix>
encodeDataPrefix(Tag tag, uint64 count, size_type msize, Fields... fields) noexcept {
	constexpr auto prefixSize = Prefix::capacity();
	static_assert(prefixSize == headerSize() + (sizeof(size_type) + ... + sizeof(Fields)));
	if (msize < prefixSize || count > msize - prefixSize) {
		return getCannedError(CannedError::InvalidMessageSize);
	}

	Prefix	   prefix;
	ByteWriter output{prefix};
	Encoder	   encoder{output};
	auto const header = MessageHeader{narrow_cast<size_type>(prefixSize + count), messageCodeOf<Message>(), tag};
	encoder << header;
	(encoder << ... << fields) << narrow_cast<size_type>(count);
	if (auto status = encoder.status(); !status) {
		return status.moveError();
	}

	return Ok(mv(prefix));
}

}  // namespace


styxe::Result<ReadResponsePrefix>
styxe::encodeReadResponsePrefix(Tag tag, uint64 count, size_type msize) noexcept {
	return encodeDataPrefix<ReadResponsePrefix, Response::Read>(tag, count, msize);
}


styxe::Result<WriteRequestPrefix>
styxe::encodeWriteRequestPrefix(Tag tag, Request::Partial::Write request, uint64 count, size_type msize) noexcept {
	return encodeDataPrefix<WriteRequestPrefix, Request::Write>(tag, count, msize, request.fid, request.offset);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Version const& message) {
	return encode(writer, message, message.msize, message.version);
}

ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Auth const& message) {
	return encode(writer, message, message.qid);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Error const& message) {
	return encode(writer, message, message.ename);
}

ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Flush const& message) {
	return encode(writer, message);
}

ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Attach const& message) {
	return encode(writer, message, message.qid);
}

ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Walk const& response) {
	if (response.nqids > kMaxWalkElements) {
		writer.rejectMessage(CannedError::TooManyWalkElements);
		return writer;
	}

	auto& e = writer.messageTypeOf<Response::Walk>();
	e << response.nqids;

	for (decltype(response.nqids) i = 0; i < response.nqids; ++i) {
			e << response.qids[i];
	}
	writer.updateMessageSize();

	return writer;
}

ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Open const& message) {
	return encode(writer, message, message.qid, message.iounit);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Create const& message) {
	return encode(writer, message, message.qid, message.iounit);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Read const& message) {
	return encode(writer, message, message.data);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Write const& message) {
	return encode(writer, message, message.count);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Clunk const& message) {
	return encode(writer, message);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Remove const& message) {
	return encode(writer, message);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::Stat const& message) {
	return encodeStatMessage(writer, message, message.data);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, Response::WStat const& message) {
	return encode(writer, message);
}



RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Version const& message) {
	return encode(writer, message, message.msize, message.version);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Auth const& message) {
	return encode(writer, message, message.afid, message.uname, message.aname);
}

RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Flush const& message) {
	return encode(writer, message, message.oldtag);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Attach const& message) {
	return encode(writer, message, message.fid, message.afid, message.uname, message.aname);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Walk const& message) {
	return encode(writer, message, message.fid, message.newfid, message.path);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Open const& message) {
	return encode(writer, message, message.fid, message.mode.mode);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Create const& message) {
	return encode(writer, message, message.fid, message.name, message.perm, message.mode.mode);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Read const& message) {
	return encode(writer, message, message.fid, message.offset, message.count);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Write const& message) {
	return encode(writer, message, message.fid, message.offset, message.data);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Clunk const& message) {
	return encode(writer, message, message.fid);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Remove const& message) {
	return encode(writer, message, message.fid);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::Stat const& message) {
	return encode(writer, message, message.fid);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, Request::WStat const& message) {
	return encodeStatMessage(writer, message, message.stat, message.fid);
}








PartialPathWriter
styxe::operator<< (RequestWriter& writer, Request::Partial::Walk const& response) {
	writer.messageTypeOf<Request::Walk>()
			<< response.fid
			<< response.newfid;

	return PartialPathWriter{writer};
}

PartialDataWriter
styxe::operator<< (RequestWriter& writer, Request::Partial::Write const& message) {
	writer.messageTypeOf<Request::Write>()
			<< message.fid
			<< message.offset;

	return PartialDataWriter{writer};
}


PartialDataWriter
styxe::operator<< (ResponseWriter& writer, Response::Partial::Read const&) {
	writer.messageTypeOf<Response::Read>();

	return PartialDataWriter{writer};
}


PartialStringWriter
styxe::operator<< (ResponseWriter& writer, Response::Partial::Error const&) {
	writer.messageTypeOf<Response::Error>();

	return PartialStringWriter{writer};
}



size_type
styxe::protocolSize(Qid const&) noexcept {
	static constexpr size_type kQidSize = sizeof(Qid::type) + sizeof(Qid::version) + sizeof(Qid::path);

	// Qid has a fixed size of 13 bytes, lets keep it that way
	static_assert(kQidSize == 13, "Incorrect Qid struct size");

	return kQidSize;
}


size_type
styxe::protocolSize(styxe::Stat const& stat) noexcept {
	return  protocolSize(stat.size) +
			protocolSize(stat.type) +
			protocolSize(stat.dev) +
			protocolSize(stat.qid) +
			protocolSize(stat.mode) +
			protocolSize(stat.atime) +
			protocolSize(stat.mtime) +
			protocolSize(stat.length) +
			protocolSize(stat.name) +
			protocolSize(stat.uid) +
			protocolSize(stat.gid) +
			protocolSize(stat.muid);
}




DirListingWriter::DirListingWriter(ResponseWriter& writer, Solace::uint32 maxBytes, Solace::uint64 offset) noexcept
		: _offset{offset}
		, _maxBytes{maxBytes}
		, _writer{writer}
{
	auto& encoder = _writer.messageType(asByte(MessageType::RRead));
	_dataPosition = encoder.buffer().position();
	encoder << MemoryView{}; 	// Prime writer with 0 size read response
	_writer.updateMessageSize();
}


void DirListingWriter::updateDataSize() {
	_writer.encoder().patch(_dataPosition, _bytesEncoded);
	_writer.updateMessageSize();
}


template <typename StatType>
DirListingWriter::Status
DirListingWriter::writeEntry(StatType const& stat) {
	auto& encoder = _writer.encoder();
	if (!encoder.ok()) {
		return Status::Invalid;
	}

	auto const size = trySizeStat(stat);
	if (!size) {
		encoder.fail(CannedError::InvalidStatSize);
		_writer.updateMessageSize();
		return Status::Invalid;
	}
	auto const length = static_cast<size_type>(*size + sizeof(stat.size));
	if (_bytesTraversed < _offset) {
		if (length > _offset - _bytesTraversed) {
			encoder.fail(CannedError::InvalidDirectoryEntry);
			_writer.updateMessageSize();
			return Status::Invalid;
		}
		_bytesTraversed += length;
		return Status::Skipped;
	}

	if (length > _maxBytes - _bytesEncoded || length > encoder.buffer().remaining()) {
		return Status::Full;
	}

	encoder << stat;
	if (!encoder.ok()) {
		_writer.updateMessageSize();
		return Status::Invalid;
	}
	_bytesEncoded += length;
	updateDataSize();
	if (!encoder.ok()) {
		_bytesEncoded -= length;
		return Status::Invalid;
	}
	_bytesTraversed += length;
	return Status::Written;
}


DirListingWriter::Status
DirListingWriter::encodeEntry(Stat const& stat) {
	return writeEntry(stat);
}


DirListingWriter::Status
DirListingWriter::encodeEntry(_9P2000U::StatEx const& stat) {
	return writeEntry(stat);
}


bool
DirListingWriter::encode(Stat const& stat) {
	auto const status = encodeEntry(stat);
	return status == Status::Skipped || status == Status::Written;
}


bool
DirListingWriter::encode(_9P2000U::StatEx const& stat) {
	auto const status = encodeEntry(stat);
	return status == Status::Skipped || status == Status::Written;
}
