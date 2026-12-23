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
#ifndef STYXE_9P_HPP
#define STYXE_9P_HPP

#include "styxe/errorDomain.hpp"

#include <solace/assert.hpp>
#include <solace/types.hpp>
#include <solace/variableSpan.hpp>

#include <limits>


namespace styxe {

/** Network protocol uses fixed width int32 to represent size of data in bytes */
using size_type = Solace::uint32;

/** Network protocol uses fixed width int16 to represent variable datum size */
using var_datum_size_type = Solace::uint16;

/** Type of message Tag */
using Tag = Solace::uint16;

/** Type of file identifiers client uses to identify a ``current file`` on the server*/
using Fid = Solace::uint32;

/// Maximum number of names or QIDs in a single walk.
inline constexpr var_datum_size_type kMaxWalkElements = 16;

/** A contigues sequence of string used by the protocol to encode a path */
using WalkPath = Solace::VariableSpan<Solace::StringView, var_datum_size_type, Solace::EncoderType::LittleEndian>;

/** String const for unknow version. */
inline constexpr Solace::StringLiteral kUnknownProtocolVersion{"unknown"};

/** Special value of a message tag representing 'no tag'. */
inline constexpr Tag kNoTag = static_cast<Tag>(~0);

/** Special value of a message FID representing 'no Fid'. */
inline constexpr Fid kNoFID = static_cast<Fid>(~0);

/**
 * Fixed size common message header that all messages start with
 */
struct MessageHeader {
	size_type       messageSize{0};    //!< Size of the message including size of the header and size field itself
	Solace::byte	type{0};           //!< Type of the message. @see MessageType.
	Tag             tag{0};            //!< Message tag for concurrent messages.

	/// Use this for a header that has not been validated yet.
	[[nodiscard]] Result<size_type> tryPayloadSize() const noexcept;

	/// Requires a valid frame size, as returned by parseMessageHeader().
	constexpr size_type payloadSize() const;
};


/**
 * Get size in bytes of the mandatory protocol message header.
 * @see MessageHeader
 * @return Size in bytes of the mandatory protocol message header.
 */
inline
constexpr size_type headerSize() noexcept {
	// Note: don't use sizeof(MessageHeader) due to possible padding
	return sizeof(MessageHeader::messageSize) +
			sizeof(MessageHeader::type) +
			sizeof(MessageHeader::tag);
}

inline constexpr size_type MaxPayloadSize = (std::numeric_limits<size_type>::max)() - headerSize();

inline constexpr size_type
MessageHeader::payloadSize() const {
	if (messageSize < headerSize()) {
		Solace::assertFail("MessageHeader: incomplete header");
	}
	return messageSize - headerSize();
}

inline Result<size_type>
MessageHeader::tryPayloadSize() const noexcept {
	if (messageSize < headerSize()) {
		return getCannedError(CannedError::IllFormedHeader_FrameTooShort);
	}
	return Solace::Ok(payloadSize());
}

/// Construct a header for a known-valid count. Use tryMakeHeaderWithPayload for external sizes.
inline constexpr MessageHeader
makeHeaderWithPayload(Solace::byte type, Tag tag, Solace::uint64 payloadSize) {
	if (payloadSize > MaxPayloadSize) {
		Solace::assertFail("MessageHeader: payload too large");
	}
	return {static_cast<size_type>(headerSize() + payloadSize), type, tag};
}

[[nodiscard]] inline Result<MessageHeader>
tryMakeHeaderWithPayload(Solace::byte type, Tag tag, Solace::uint64 payloadSize) noexcept {
	if (payloadSize > MaxPayloadSize) {
		return getCannedError(CannedError::InvalidMessageSize);
	}
	return Solace::Ok(makeHeaderWithPayload(type, tag, payloadSize));
}


/**
 * The qid represents the server's unique identification for the file being accessed:
 * two files on the same server hierarchy are the same if and only if their qids are the same.
 */
struct Qid {
	Solace::uint64  path;		  //!< Unique identifier of a file used by the server.
	Solace::uint32	version;	  //!< Version of the file if FS supports file versioning.
	Solace::byte	type;		  //!< Type of the file this qid referse to. @see DirMode for details.
};


inline
bool operator== (Qid const& lhs, Qid const& rhs) noexcept {
	return (lhs.path == rhs.path &&
			lhs.version == rhs.version &&
			lhs.type == rhs.type);
}

inline
bool operator!= (Qid const& lhs, Qid const& rhs) noexcept {
		return !(lhs == rhs);
}

/**
 * Helper function to convert message type to byte-code.
 */
template <typename T>
constexpr Solace::byte messageCodeOf() noexcept = delete;


static_assert(sizeof(size_type) == 4, "Protocol size type is uint32");
static_assert(sizeof(Tag) == 2, "Tag is uint16");
static_assert(sizeof(Fid) == 4, "Fid is uint32");
static_assert(sizeof(var_datum_size_type) == 2, "Var datum size is uint16");
static_assert(sizeof(MessageHeader::type) == 1,	"MessageType should be 1 byte");
static_assert(headerSize() == 7,				"9P message header size is 7 bytes");

}  // end of namespace styxe
#endif  // STYXE_9P_HPP
