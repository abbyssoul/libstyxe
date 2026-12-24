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

#include "styxe/styxe.hpp"

#include <gtest/gtest.h>

#include <limits>

namespace {

using namespace styxe;
using Solace::byte;
using Solace::ByteReader;
using Solace::ByteWriter;
using Solace::MemoryView;
using Solace::StringView;
using Solace::wrapMemory;

// Fixed wire fixtures produced separately with Python struct.pack, little endian.
// Header format <IBH, tag 0x1234. Payload formats below use literal opcodes, never Styxe's encoder.
// 118: <IQI3s
constexpr byte Write[] = {0x1a, 0x0, 0x0, 0x0, 0x76, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12, 0x8, 0x7,
						  0x6,	0x5, 0x4, 0x3, 0x2,	 0x1,  0x3,	 0x0,  0x0,	 0x0,  0x41, 0x0, 0xff};
// 117: <I3s
constexpr byte ReadReply[] = {0xe, 0x0, 0x0, 0x0, 0x75, 0x34, 0x12, 0x3, 0x0, 0x0, 0x0, 0x41, 0x0, 0xff};
// 104: <IIH3sH1sI
constexpr byte UnixAttach[] = {0x1b, 0x0, 0x0, 0x0,	 0x68, 0x34, 0x12, 0x9, 0x0,  0x0,	0x0, 0xff, 0xff, 0xff,
							   0xff, 0x3, 0x0, 0x62, 0x6f, 0x62, 0x1,  0x0, 0x2f, 0xe9, 0x3, 0x0,  0x0};
// 107: <H3sI
constexpr byte UnixError[] = {0x10, 0x0, 0x0, 0x0, 0x6b, 0x34, 0x12, 0x3, 0x0, 0x62, 0x61, 0x64, 0xd, 0x0, 0x0, 0x0};
// 152: <IHH3s
constexpr byte ErlangRead[] = {0x12, 0x0, 0x0, 0x0, 0x98, 0x34, 0x12, 0xc,	0x0,
							   0x0,	 0x0, 0x1, 0x0, 0x3,  0x0,	0x63, 0x66, 0x67};
// 155: <I
constexpr byte ErlangWritten[] = {0xb, 0x0, 0x0, 0x0, 0x9b, 0x34, 0x12, 0x40, 0xe2, 0x1, 0x0};
// 12: <II
constexpr byte LinuxOpen[] = {0xf, 0x0, 0x0, 0x0, 0xc, 0x34, 0x12, 0x58, 0x0, 0x0, 0x0, 0x3, 0x2, 0x1, 0x0};
// 7: <I
constexpr byte LinuxError[] = {0xb, 0x0, 0x0, 0x0, 0x7, 0x34, 0x12, 0xd, 0x0, 0x0, 0x0};

Result<RequestMessage>
request(StringView version, MemoryView bytes) {
	ByteReader reader{bytes};
	auto	   frame = readFrame(reader, 8192);
	if (!frame) {
		return frame.moveError();
	}
	EXPECT_FALSE(reader.hasRemaining());
	EXPECT_EQ(0x1234, (*frame).header.tag);
	ByteReader payload{(*frame).payload};
	auto	   parser = createRequestParser(version, 8192 - 7);
	if (!parser) {
		return parser.moveError();
	}
	return (*parser).parseRequest((*frame).header, payload);
}


Result<ResponseMessage>
response(StringView version, MemoryView bytes) {
	ByteReader reader{bytes};
	auto	   frame = readFrame(reader, 8192);
	if (!frame) {
		return frame.moveError();
	}
	EXPECT_FALSE(reader.hasRemaining());
	EXPECT_EQ(0x1234, (*frame).header.tag);
	ByteReader payload{(*frame).payload};
	auto	   parser = createResponseParser(version, 8192 - 7);
	if (!parser) {
		return parser.moveError();
	}
	return (*parser).parseResponse((*frame).header, payload);
}

}  // namespace


TEST(WireFrames, baseBinaryDataAndPartialWriters) {
	auto const write = request("9P2000", wrapMemory(Write));
	ASSERT_TRUE(write);
	auto const& message = std::get<Request::Write>(*write);
	EXPECT_EQ(0x12345678U, message.fid);
	EXPECT_EQ(0x0102030405060708ULL, message.offset);
	auto const data = wrapMemory(Write).slice(23, 26);
	EXPECT_EQ(data, message.data);
	auto const read = response("9P2000", wrapMemory(ReadReply));
	ASSERT_TRUE(read);
	EXPECT_EQ(data, std::get<Response::Read>(*read).data);

	byte		  storage[64]{};
	ByteWriter	  output{wrapMemory(storage)};
	RequestWriter client{output, 0x1234};
	auto		  partial = client << Request::Partial::Write{0x12345678, 0x0102030405060708ULL};
	partial.data(data.slice(0, 1));
	partial.data(data.slice(1, 3));
	EXPECT_EQ(wrapMemory(Write), client.finish().unwrap());
	ResponseWriter server{output, 0x1234};
	auto		   reply = server << Response::Partial::Read{};
	reply.data(data);
	EXPECT_EQ(wrapMemory(ReadReply), server.finish().unwrap());
}


TEST(TestDetachedPayload, readResponseMatchesWireFrame) {
	auto const maybePrefix = encodeReadResponsePrefix(0x1234, 3, sizeof(ReadReply));
	ASSERT_TRUE(maybePrefix.isOk());
	auto const& prefix = maybePrefix.unwrap();
	EXPECT_EQ(11U, prefix.size());
	EXPECT_EQ(wrapMemory(ReadReply).slice(0, 11), prefix.data());

	byte	   storage[sizeof(ReadReply)]{};
	ByteWriter output{wrapMemory(storage)};
	ASSERT_TRUE(output.write(prefix).isOk());
	ASSERT_TRUE(output.write(wrapMemory(Write).slice(23, 26)).isOk());
	auto const maybeRead = response(kProtocolVersion, output.viewWritten());
	ASSERT_TRUE(maybeRead.isOk());
	EXPECT_EQ(wrapMemory(ReadReply).slice(11, 14), std::get<Response::Read>(*maybeRead).data);
}


TEST(TestDetachedPayload, writeRequestMatchesWireFrame) {
	auto const maybePrefix = encodeWriteRequestPrefix(0x1234, {0x12345678, 0x0102030405060708ULL}, 3, sizeof(Write));
	ASSERT_TRUE(maybePrefix.isOk());
	auto const& prefix = maybePrefix.unwrap();
	EXPECT_EQ(23U, prefix.size());
	EXPECT_EQ(wrapMemory(Write).slice(0, 23), prefix.data());

	byte	   storage[sizeof(Write)]{};
	ByteWriter output{wrapMemory(storage)};
	ASSERT_TRUE(output.write(prefix).isOk());
	ASSERT_TRUE(output.write(wrapMemory(ReadReply).slice(11, 14)).isOk());
	auto const maybeWrite = request(kProtocolVersion, output.viewWritten());
	ASSERT_TRUE(maybeWrite.isOk());
	auto const& write = std::get<Request::Write>(*maybeWrite);
	EXPECT_EQ(0x12345678U, write.fid);
	EXPECT_EQ(0x0102030405060708ULL, write.offset);
	EXPECT_EQ(wrapMemory(Write).slice(23, 26), write.data);
}


TEST(TestDetachedPayload, emptyPayloadProducesCompleteFrame) {
	auto const maybeRead = encodeReadResponsePrefix(0x1234, 0, 11);
	ASSERT_TRUE(maybeRead.isOk());
	auto const maybeResponse = response(kProtocolVersion, maybeRead.unwrap().data());
	ASSERT_TRUE(maybeResponse.isOk());
	EXPECT_EQ(0U, std::get<Response::Read>(*maybeResponse).data.size());

	auto const maybeWrite = encodeWriteRequestPrefix(0x1234, {7, 0}, 0, 23);
	ASSERT_TRUE(maybeWrite.isOk());
	auto const maybeRequest = request(kProtocolVersion, maybeWrite.unwrap().data());
	ASSERT_TRUE(maybeRequest.isOk());
	EXPECT_EQ(0U, std::get<Request::Write>(*maybeRequest).data.size());
}


TEST(TestDetachedPayload, checksCompleteSizeBeforeNarrowing) {
	constexpr auto MaxSize	= (std::numeric_limits<size_type>::max)();
	constexpr auto MaxCount = (std::numeric_limits<Solace::uint64>::max)();
	constexpr auto write	= Request::Partial::Write{1, 0};
	EXPECT_TRUE(encodeReadResponsePrefix(7, 0, 10).isError());
	EXPECT_TRUE(encodeWriteRequestPrefix(7, write, 0, 22).isError());
	EXPECT_TRUE(encodeReadResponsePrefix(7, 3, 13).isError());
	EXPECT_TRUE(encodeWriteRequestPrefix(7, write, 3, 25).isError());
	EXPECT_TRUE(encodeReadResponsePrefix(7, MaxSize - 11, MaxSize).isOk());
	EXPECT_TRUE(encodeWriteRequestPrefix(7, write, MaxSize - 23, MaxSize).isOk());
	EXPECT_TRUE(encodeReadResponsePrefix(7, MaxSize - 10, MaxSize).isError());
	EXPECT_TRUE(encodeWriteRequestPrefix(7, write, MaxSize - 22, MaxSize).isError());
	EXPECT_TRUE(encodeReadResponsePrefix(7, MaxCount, MaxSize).isError());
	EXPECT_TRUE(encodeWriteRequestPrefix(7, write, MaxCount, MaxSize).isError());
}


TEST(WireFrames, unixNumericIdentityAndError) {
	auto const attach = request("9P2000.u", wrapMemory(UnixAttach));
	ASSERT_TRUE(attach);
	auto const& message = std::get<_9P2000U::Request::Attach>(*attach);
	EXPECT_EQ(9U, message.fid);
	EXPECT_EQ(0xffffffffU, message.afid);
	EXPECT_EQ(StringView{"bob"}, message.uname);
	EXPECT_EQ(StringView{"/"}, message.aname);
	EXPECT_EQ(1001U, message.n_uname);
	auto const error = response("9P2000.u", wrapMemory(UnixError));
	ASSERT_TRUE(error);
	auto const& value = std::get<_9P2000U::Response::Error>(*error);
	EXPECT_EQ(StringView{"bad"}, value.ename);
	EXPECT_EQ(13U, value.errcode);
}


TEST(WireFrames, erlangPathAndWriteCount) {
	auto const read = request("9P2000.e", wrapMemory(ErlangRead));
	ASSERT_TRUE(read);
	auto const& message = std::get<_9P2000E::Request::ShortRead>(*read);
	EXPECT_EQ(12U, message.fid);
	ASSERT_EQ(1U, message.path.size());
	EXPECT_EQ(StringView{"cfg"}, *message.path.begin());
	auto const written = response("9P2000.e", wrapMemory(ErlangWritten));
	ASSERT_TRUE(written);
	EXPECT_EQ(123456U, std::get<_9P2000E::Response::ShortWrite>(*written).count);
}


TEST(WireFrames, linuxFlagsAndNumericError) {
	auto const open = request("9P2000.L", wrapMemory(LinuxOpen));
	ASSERT_TRUE(open);
	auto const& message = std::get<_9P2000L::Request::LOpen>(*open);
	EXPECT_EQ(88U, message.fid);
	EXPECT_EQ(0x10203U, message.flags);
	auto const error = response("9P2000.L", wrapMemory(LinuxError));
	ASSERT_TRUE(error);
	EXPECT_EQ(13U, std::get<_9P2000L::Response::LError>(*error).ecode);
}


TEST(WireFrames, everySplitAndConsecutiveFrames) {
	byte	   storage[sizeof(Write) + sizeof(LinuxOpen)]{};
	ByteWriter output{wrapMemory(storage)};
	ASSERT_TRUE(output.write(wrapMemory(Write)));
	ASSERT_TRUE(output.write(wrapMemory(LinuxOpen)));
	for (std::size_t length = 0; length < sizeof(storage); ++length) {
		ByteReader input{output.viewWritten().slice(0, length)};
		if (length >= sizeof(Write)) {
			auto const first = readFrame(input, sizeof(Write));
			ASSERT_TRUE(first);
			EXPECT_EQ(118U, (*first).header.type);
			EXPECT_EQ(sizeof(Write), input.position());
		}
		auto const before	  = input.position();
		auto const incomplete = readFrame(input, 8192);
		ASSERT_FALSE(incomplete);
		EXPECT_EQ(getCannedError(CannedError::NotEnoughData), incomplete.getError());
		EXPECT_EQ(before, input.position());
	}
	ByteReader input{output.viewWritten()};
	EXPECT_FALSE(readFrame(input, sizeof(Write) - 1));
	EXPECT_EQ(0U, input.position());
	ASSERT_TRUE(readFrame(input, sizeof(Write)));
	auto const second = readFrame(input, sizeof(LinuxOpen));
	ASSERT_TRUE(second);
	EXPECT_EQ(12U, (*second).header.type);
	EXPECT_EQ(8U, (*second).payload.size());
	EXPECT_FALSE(input.hasRemaining());
}


TEST(WireFrames, invalidLengthLeavesFrameUntouched) {
	constexpr byte Short[] = {6, 0, 0, 0, 118, 0, 0};
	ByteReader	   input{wrapMemory(Short)};
	auto const	   frame = readFrame(input, 8192);
	ASSERT_FALSE(frame);
	EXPECT_EQ(getCannedError(CannedError::IllFormedHeader_FrameTooShort), frame.getError());
	EXPECT_EQ(0U, input.position());
}
