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
#pragma once
#ifndef STYXE_MESSAGEPARSER_HPP
#define STYXE_MESSAGEPARSER_HPP

#include "styxe/9p2000.hpp"
#include "styxe/9p2000e.hpp"
#include "styxe/9p2000u.hpp"
#include "styxe/9p2000L.hpp"

#include <array>
#include <functional>
#include <variant>


namespace styxe {

/// Type representing a request message
using RequestMessage = std::variant<
							Request::Version,
							Request::Auth,
							Request::Flush,
							Request::Attach,
							Request::Walk,
							Request::Open,
							Request::Create,
							Request::Read,
							Request::Write,
							Request::Clunk,
							Request::Remove,
							Request::Stat,
							Request::WStat,
							// 9P2000.u extended messages
							_9P2000U::Request::Auth,
							_9P2000U::Request::Attach,
							_9P2000U::Request::Create,
							_9P2000U::Request::WStat,
							// 9p2000.e exrta messages
							_9P2000E::Request::Session,
							_9P2000E::Request::ShortRead,
							_9P2000E::Request::ShortWrite,
							// 9P2000.L extra messages
							_9P2000L::Request::StatFS,
							_9P2000L::Request::LOpen,
							_9P2000L::Request::LCreate,
							_9P2000L::Request::Symlink,
							_9P2000L::Request::MkNode,
							_9P2000L::Request::Rename,
							_9P2000L::Request::ReadLink,
							_9P2000L::Request::GetAttr,
							_9P2000L::Request::SetAttr,
							_9P2000L::Request::XAttrWalk,
							_9P2000L::Request::XAttrCreate,
							_9P2000L::Request::ReadDir,
							_9P2000L::Request::FSync,
							_9P2000L::Request::Lock,
							_9P2000L::Request::GetLock,
							_9P2000L::Request::Link,
							_9P2000L::Request::MkDir,
							_9P2000L::Request::RenameAt,
							_9P2000L::Request::UnlinkAt
							>;

/// Type representing a response message
using ResponseMessage = std::variant<
							Response::Version,
							Response::Auth,
							Response::Attach,
							Response::Error,
							Response::Flush,
							Response::Walk,
							Response::Open,
							Response::Create,
							Response::Read,
							Response::Write,
							Response::Clunk,
							Response::Remove,
							Response::Stat,
							Response::WStat,
							// 9P2000.u extended messages
							_9P2000U::Response::Error,
							_9P2000U::Response::Stat,
							// 9p2000.e exrta messages
							_9P2000E::Response::Session,
							_9P2000E::Response::ShortRead,
							_9P2000E::Response::ShortWrite,
							// 9P2000.L extra messages
							_9P2000L::Response::LError,
							_9P2000L::Response::StatFS,
							_9P2000L::Response::LOpen,
							_9P2000L::Response::LCreate,
							_9P2000L::Response::Symlink,
							_9P2000L::Response::MkNode,
							_9P2000L::Response::Rename,
							_9P2000L::Response::ReadLink,
							_9P2000L::Response::GetAttr,
							_9P2000L::Response::SetAttr,
							_9P2000L::Response::XAttrWalk,
							_9P2000L::Response::XAttrCreate,
							_9P2000L::Response::ReadDir,
							_9P2000L::Response::FSync,
							_9P2000L::Response::Lock,
							_9P2000L::Response::GetLock,
							_9P2000L::Response::Link,
							_9P2000L::Response::MkDir,
							_9P2000L::Response::RenameAt,
							_9P2000L::Response::UnlinkAt
							>;

using RequestParseFunc = Solace::Result<RequestMessage, Error> (*)(Solace::ByteReader& );
using ResponseParseFunc = Solace::Result<ResponseMessage, Error> (*)(Solace::ByteReader& );

using RequestParseTable = std::array<RequestParseFunc, 1 << 8*sizeof(MessageHeader::type)>;
using ResponseParseTable = std::array<ResponseParseFunc, 1 << 8*sizeof(MessageHeader::type)>;

/// Type alias for message code -> StringView mapping.
using VersionedNameMapper = Solace::StringView (*)(Solace::byte) noexcept;


/**
 * Check that message heared is valid for given parser configuration
 * @param header Header to check
 * @param dataAvailible number of bytes avaliable in the message buffer.
 * @param maxMessageSize Maximun message size
 * @return Error if header is not valid or none.
 */
Result<void>
validateHeader(MessageHeader header, Solace::ByteReader::size_type dataAvailible, size_type maxMessageSize) noexcept;


/**
 * Parse 9P message header from a byte buffer.
 * @param byteStream Byte buffer to read message header from.
 * @return Resulting message header if parsed successfully or an error otherwise.
 */
Result<MessageHeader>
parseMessageHeader(Solace::ByteReader& byteStream);

/// A complete message. The payload borrows the input storage.
struct Frame {
	MessageHeader	   header;
	Solace::MemoryView payload;
};

/// Consume one frame only on success. NotEnoughData means the caller can retry with more bytes.
[[nodiscard]] Result<Frame> readFrame(Solace::ByteReader& input, size_type maxMessageSize) noexcept;

/**
 * Parse a version request message from a byte stream.
 * @param header Fixed-size message header.
 * @param byteStream A byte stream to parse a request from.
 * @return Either a parsed request message or an error.
 */
Result<Request::Version>
parseVersionRequest(MessageHeader header, Solace::ByteReader& byteStream, size_type maxMessageSize);


namespace detail {
struct ParserFactory;
}

/// Parsers are immutable. Message fields borrow the caller's frame buffer.
class ParserBase {
public:
	Solace::StringView messageName(Solace::byte messageType) const noexcept;
	size_type		   maxMessageSize() const noexcept { return _maxMessageSize; }

protected:
	constexpr ParserBase(size_type messageSize, VersionedNameMapper mapper) noexcept
		: _maxMessageSize{messageSize}
		, _nameMapper{mapper} {}

	Result<RequestMessage>	decodeRequest(RequestParseTable const& table, MessageHeader header,
										  Solace::ByteReader& data) const;
	Result<ResponseMessage> decodeResponse(ResponseParseTable const& table, MessageHeader header,
										   Solace::ByteReader& data) const;

private:
	size_type			_maxMessageSize;
	VersionedNameMapper _nameMapper;
};

/// Built-in dialects borrow static tables. A custom parser holds its own table inline.
template <typename Storage>
class BasicRequestParser final : public ParserBase {
public:
	Result<RequestMessage> parseRequest(MessageHeader header, Solace::ByteReader& data) const {
		return decodeRequest(_table, header, data);
	}

private:
	friend struct detail::ParserFactory;

	BasicRequestParser(size_type messageSize, VersionedNameMapper mapper, Storage table) noexcept
		: ParserBase{messageSize, mapper}
		, _table{Solace::mv(table)} {}

	Storage _table;
};

using RequestParser		  = BasicRequestParser<std::reference_wrapper<RequestParseTable const>>;
using CustomRequestParser = BasicRequestParser<RequestParseTable>;

/// maxPayloadSize is the negotiated msize minus headerSize().
[[nodiscard]] Result<RequestParser> createRequestParser(Solace::StringView version,
														Solace::uint64	   maxPayloadSize) noexcept;

/// Copy a custom opcode table. Null slots reject unsupported opcodes.
[[nodiscard]] Result<CustomRequestParser> createCustomRequestParser(Solace::uint64			 maxPayloadSize,
																	VersionedNameMapper		 mapper,
																	RequestParseTable const& table) noexcept;


/// Built-in dialects borrow static tables. A custom parser holds its own table inline.
template <typename Storage>
class BasicResponseParser final : public ParserBase {
public:
	Result<ResponseMessage> parseResponse(MessageHeader header, Solace::ByteReader& data) const {
		return decodeResponse(_table, header, data);
	}

private:
	friend struct detail::ParserFactory;

	BasicResponseParser(size_type messageSize, VersionedNameMapper mapper, Storage table) noexcept
		: ParserBase{messageSize, mapper}
		, _table{Solace::mv(table)} {}

	Storage _table;
};

using ResponseParser	   = BasicResponseParser<std::reference_wrapper<ResponseParseTable const>>;
using CustomResponseParser = BasicResponseParser<ResponseParseTable>;

/// maxPayloadSize is the negotiated msize minus headerSize().
[[nodiscard]] Result<ResponseParser> createResponseParser(Solace::StringView version,
														  Solace::uint64	 maxPayloadSize) noexcept;

/// Copy a custom opcode table. Null slots reject unsupported opcodes.
[[nodiscard]] Result<CustomResponseParser> createCustomResponseParser(Solace::uint64			maxPayloadSize,
																	  VersionedNameMapper		mapper,
																	  ResponseParseTable const& table) noexcept;


// Type constraints
static_assert(std::is_move_assignable_v<ParserBase>,			"ParserBase should be movable");
static_assert(std::is_move_assignable_v<ResponseParser>,		"ResponseParser should be movable");
static_assert(std::is_move_assignable_v<RequestParser>,			"RequestParser should be movable");

static_assert(std::is_move_assignable_v<RequestMessage>,		"RequestMessage should be movable");
static_assert(std::is_move_assignable_v<ResponseMessage>,		"ResponseMessage should be movable");


}  // end of namespace styxe
#endif  // STYXE_MESSAGEPARSER_HPP
