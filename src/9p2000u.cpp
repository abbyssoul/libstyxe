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

#include "styxe/9p2000u.hpp"

#include "stat_helper.hpp"

using namespace Solace;
using namespace styxe;


const StringLiteral _9P2000U::kProtocolVersion{"9P2000.u"};
const uint32		_9P2000U::kNonUid{static_cast<uint32>(~0)};


RequestWriter&
styxe::operator<< (RequestWriter& writer, _9P2000U::Request::Auth const& message) {
	return encode(writer, message, message.afid, message.uname, message.aname, message.n_uname);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, _9P2000U::Request::Attach const& message) {
	return encode(writer, message,
				  message.fid,
				  message.afid,
				  message.uname,
				  message.aname,
				  message.n_uname);
}


RequestWriter&
styxe::operator<< (RequestWriter& writer, _9P2000U::Request::Create const& message) {
	return encode(writer, message,
				  message.fid,
				  message.name,
				  message.perm,
				  message.mode.mode,
				  message.extension);
}

RequestWriter&
styxe::operator<< (RequestWriter& writer, _9P2000U::Request::WStat const& message) {
	return encodeStatMessage(writer, message, message.stat, message.fid);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, _9P2000U::Response::Error const& message) {
	return encode(writer, message, message.ename, message.errcode);
}


ResponseWriter&
styxe::operator<< (ResponseWriter& writer, _9P2000U::Response::Stat const& message) {
	return encodeStatMessage(writer, message, message.data);
}


styxe::Result<ByteReader&>
styxe::operator>> (ByteReader& data, _9P2000U::Request::Auth& dest) {
	return (data >> static_cast<Request::Auth&>(dest))
			.then([&](ByteReader& reader) {
				return decode(reader, dest.n_uname);
			});
}


styxe::Result<ByteReader&>
styxe::operator>> (ByteReader& data, _9P2000U::Request::Attach& dest) {
	return (data >> static_cast<Request::Attach&>(dest))
			.then([&](ByteReader& reader) {
				return decode(reader, dest.n_uname);
			});
}

styxe::Result<ByteReader&>
styxe::operator>> (ByteReader& data, _9P2000U::Request::Create& dest) {
	return (data >> static_cast<Request::Create&>(dest))
			.then([&](ByteReader& reader) {
				return decode(reader, dest.extension);
			});
}


styxe::Result<ByteReader&>
styxe::operator>> (ByteReader& data, _9P2000U::Request::WStat& dest) {
	var_datum_size_type statSize{};
	return decodeStatMessage(data, statSize, dest.stat, dest.fid);
}


styxe::Result<ByteReader&>
styxe::operator>> (ByteReader& data, _9P2000U::Response::Error& dest) {
	return (data >> static_cast<Response::Error&>(dest))
			.then([&](ByteReader& reader) {
				return decode(reader, dest.errcode);
			});
}

styxe::Result<ByteReader&>
styxe::operator>> (ByteReader& data, _9P2000U::Response::Stat& dest) {
	return decodeStatMessage(data, dest.statSize, dest.data);
}

size_type styxe::protocolSize(_9P2000U::StatEx const& value) noexcept {
	return protocolSize(static_cast<Stat const&>(value))
			+ protocolSize(value.extension)
			+ protocolSize(value.n_uid)
			+ protocolSize(value.n_gid)
			+ protocolSize(value.n_muid);
}

Encoder&
styxe::_9P2000U::operator<< (Encoder& encoder, StatEx const& value) {
	return writeStat(encoder, value, value.extension, value.n_uid, value.n_gid, value.n_muid);
}

styxe::Result<Decoder&>
styxe::_9P2000U::operator>> (Decoder& decoder, StatEx& dest) {
	return readStat(decoder, dest, dest.extension, dest.n_uid, dest.n_gid, dest.n_muid);
}
