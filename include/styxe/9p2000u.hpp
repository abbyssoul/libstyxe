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
#ifndef STYXE_9P2000U_HPP
#define STYXE_9P2000U_HPP

#include "styxe/9p2000.hpp"


namespace styxe {
namespace _9P2000U {

/// Protocol version literal
inline constexpr Solace::StringLiteral kProtocolVersion{"9P2000.u"};

/// "Magic value" to indicate no valid uid.
inline constexpr Solace::uint32 kNonUid = static_cast<Solace::uint32>(~0);


enum class MessageType : Solace::byte {
	/// 9p2000.u adds no new messages but extand existing
};

/**
 * 9p2000.U extented version of Stat struct.
 * @see Stat.
 */
struct StatEx: public Stat {
/* 9p2000.u extensions */
	Solace::StringView extension;   //!< UNIX extension to store data about special files (links, devices, pipes, etc.)
	Solace::uint32 n_uid;			//!< numeric id of the user who owns the file
	Solace::uint32 n_gid;			//!< numeric id of the group associated with the file
	Solace::uint32 n_muid;			//!< numeric id of the user who last modified the file
};


inline
bool operator== (StatEx const& lhs, StatEx const& rhs) noexcept {
	return static_cast<Stat const&>(lhs) == static_cast<Stat const&>(rhs) &&
			lhs.extension == rhs.extension &&
			lhs.n_uid == rhs.n_uid &&
			lhs.n_gid == rhs.n_gid &&
			lhs.n_muid == rhs.n_muid;
}

inline
bool operator!= (StatEx const& lhs, StatEx const& rhs) noexcept {
	return !(lhs == rhs);
}

Encoder& operator<< (Encoder& encoder, StatEx const& value);


/** Decode a Stat struct from the stream.
 * @param decoder A data stream to read a value from.
 * @param dest An address where to store decoded value.
 * @return Ref to the decoder or Error if operation has failed.
 */
Solace::Result<Decoder&, Error> operator>> (Decoder& decoder, StatEx& dest);


/// 9P2000.u protocol messages
struct Request {

	/// Messages to establish a connection.
	struct Auth : public ::styxe::Request::Auth {
		Solace::uint32		n_uname;  //!< A numeric uname to map a string to a numeric id.
	};

	/// A fresh introduction from a user on the client machine to the server.
	struct Attach : public ::styxe::Request::Attach {
		Solace::uint32		n_uname;  //!< A numeric uname to map a string to a numeric id.
	};

	/**
	 * The create request asks the file server to create a new file with the name supplied,
	 * in the directory (dir) represented by fid, and requires write permission in the directory.
	 * The owner of the file is the implied user id of the request.
	 */
	struct Create : public ::styxe::Request::Create {
		Solace::StringView  extension;   //!< extension
	};

	/**
	 * A request to update file stat fields.
	 */
	struct WStat {
		Fid			fid;    //!< Fid of the file to update stats on.
		StatEx		stat;   //!< New stats to update file info to.
	};

};


/// 9P2000.u messages
struct Response {

	/// Error resoponse from a server
	struct Error: public ::styxe::Response::Error {
		Solace::uint32		errcode;  //!< Error code
	};

	/// Stat response
	struct Stat {
		var_datum_size_type statSize;  //!< Outer byte count including the inner length. Computed on write.
		StatEx			data;			//!< File stat data
	};
};


/**
 * Get a string representation of the message name given the op-code.
 * @param messageType Message op-code to convert to a string.
 * @return A string representation of a given message code.
 */
inline
Solace::StringView
messageTypeToString(Solace::byte type) noexcept {
	// Note: 9p2000u does not introduce new messages but extend existing
	return ::styxe::messageTypeToString(type);
}

}  // end of namespace _9P2000U


/** Serialize Auth request message into a request writer stream.
 * @param writer Bytestream to write the message to.
 * @param message A message to serilalize.
 * @return Ref to writer for fluent interface.
 */
RequestWriter& operator<< (RequestWriter& writer, _9P2000U::Request::Auth const& message);

/** Serialize Attach request message into a request writer stream.
 * @param writer Bytestream to write the message to.
 * @param message A message to serilalize.
 * @return Ref to writer for fluent interface.
 */
RequestWriter& operator<< (RequestWriter& writer, _9P2000U::Request::Attach const& message);

/** Serialize Create request message into a request writer stream.
 * @param writer Bytestream to write the message to.
 * @param message A message to serilalize.
 * @return Ref to writer for fluent interface.
 */
RequestWriter& operator<< (RequestWriter& writer, _9P2000U::Request::Create const& message);

/** Serialize WStat request message into a request writer stream.
 * @param writer Bytestream to write the message to.
 * @param message A message to serilalize.
 * @return Ref to writer for fluent interface.
 */
RequestWriter& operator<< (RequestWriter& writer, _9P2000U::Request::WStat const& message);

/** Serialize Error response message into a request writer stream.
 * @param writer Bytestream to write the message to.
 * @param message A message to serilalize.
 * @return Ref to writer for fluent interface.
 */
ResponseWriter& operator<< (ResponseWriter& writer, _9P2000U::Response::Error const& message);

/** Serialize Stat response message into a request writer stream.
 * @param writer Bytestream to write the message to.
 * @param message A message to serilalize.
 * @return Ref to writer for fluent interface.
 */
ResponseWriter& operator<< (ResponseWriter& writer, _9P2000U::Response::Stat const& message);


Solace::Result<Solace::ByteReader&, Error>
operator>> (Solace::ByteReader& data, _9P2000U::Request::Auth& dest);
Solace::Result<Solace::ByteReader&, Error>
operator>> (Solace::ByteReader& data, _9P2000U::Request::Attach& dest);
Solace::Result<Solace::ByteReader&, Error>
operator>> (Solace::ByteReader& data, _9P2000U::Request::Create& dest);
Solace::Result<Solace::ByteReader&, Error>
operator>> (Solace::ByteReader& data, _9P2000U::Request::WStat& dest);

Solace::Result<Solace::ByteReader&, Error>
operator>> (Solace::ByteReader& data, _9P2000U::Response::Error& dest);
Solace::Result<Solace::ByteReader&, Error>
operator>> (Solace::ByteReader& data, _9P2000U::Response::Stat& dest);


template <>
constexpr Solace::byte messageCodeOf<_9P2000U::Request::Auth>() noexcept { return asByte(MessageType::TAuth); }
template <>
constexpr Solace::byte messageCodeOf<_9P2000U::Request::Attach>() noexcept { return asByte(MessageType::TAttach); }
template <>
constexpr Solace::byte messageCodeOf<_9P2000U::Request::Create>() noexcept { return asByte(MessageType::TCreate); }
template <>
constexpr Solace::byte messageCodeOf<_9P2000U::Request::WStat>() noexcept { return asByte(MessageType::TWStat); }

template <>
constexpr Solace::byte messageCodeOf<_9P2000U::Response::Stat>() noexcept { return asByte(MessageType::RStat); }
template <>
constexpr Solace::byte messageCodeOf<_9P2000U::Response::Error>() noexcept { return asByte(MessageType::RError); }


}  // end of namespace styxe
#endif  // STYXE_9P2000U_HPP
