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
#include "../examples/fuzzInput.hpp"

#include <gtest/gtest.h>
#include <limits>
#include <sstream>
#include <vector>

namespace {

using namespace styxe;
using Solace::byte;
using Solace::ByteReader;
using Solace::ByteWriter;
using Solace::MemoryView;
using Solace::StringView;
using Solace::wrapMemory;
using Bytes = std::vector<byte>;

MemoryView view(Bytes const& bytes) {
	return wrapMemory(bytes.data(), bytes.size());
}

Result<RequestMessage>
request(byte type, Bytes const& payload, StringView version = kProtocolVersion, Tag tag = 42) {
	ByteReader data{view(payload)};
	auto const parser = createRequestParser(version, kMaxMessageSize - headerSize());

	return parser.unwrap().parseRequest(makeHeaderWithPayload(type, tag, payload.size()), data);
}

Result<ResponseMessage>
response(byte type, Bytes const& payload, StringView version = kProtocolVersion, Tag tag = 42) {
	ByteReader data{view(payload)};
	auto const parser = createResponseParser(version, kMaxMessageSize - headerSize());

	return parser.unwrap().parseResponse(makeHeaderWithPayload(type, tag, payload.size()), data);
}

}  // namespace

TEST(Parsing, walkBounds) {
	for (auto const n : {0, 1, 16, 17}) {
		Bytes names(10 + 3 * n);
		names[8] = n;
		for (auto i = 0; i < n; ++i) {
			names[10 + 3 * i] = 1;
			names[12 + 3 * i] = 'a';
		}
		Bytes qids(2 + 13 * n);
		qids[0] = n;
		EXPECT_EQ(n <= 16, request(110, names).isOk());
		EXPECT_EQ(n <= 16, response(111, qids).isOk());
	}
	EXPECT_FALSE(response(111, {1, 0, 0}));
	EXPECT_FALSE(response(111, {255, 255}));
}

TEST(Parsing, walkChecksEachComponent) {
	for (auto const type : {110, 152, 154}) {
		Bytes path(type == 110 ? 8 : 4);
		path.insert(path.end(), {2, 0, 1, 0, 'a', 2, 0, 'b'});
		EXPECT_FALSE(request(type, path, _9P2000E::kProtocolVersion));
		path.resize(path.size() - 2);
		EXPECT_FALSE(request(type, path, _9P2000E::kProtocolVersion));
	}
	EXPECT_FALSE(request(110, {1, 0, 0, 0, 2, 0, 0, 0, 1, 0, 1, 0, 0}));
}

TEST(Parsing, rejectTrailingBytesInsideDeclaredFrame) {
	EXPECT_FALSE(request(120, {1, 0, 0, 0, 1}));
	EXPECT_FALSE(response(109, {0}));
	EXPECT_FALSE(response(117, {1, 0, 0, 0, 1, 2}));
	EXPECT_FALSE(response(117, {255, 255, 255, 255}));
	Bytes version{0, 32, 0, 0, 6, 0, '9', 'P', '2', '0', '0', '0'};
	ByteReader valid{view(version)};
	ASSERT_TRUE(parseVersionRequest({19, 100, kNoTag}, valid, 19));
	version.push_back(0);
	ByteReader invalid{view(version)};
	EXPECT_FALSE(parseVersionRequest({20, 100, kNoTag}, invalid, 20));
	EXPECT_FALSE(request(100, version));
}

TEST(Parsing, messageSizeMustFit) {
	auto constexpr max = std::numeric_limits<styxe::size_type>::max();
	EXPECT_FALSE(createRequestParser(kProtocolVersion, max));
	EXPECT_FALSE(createResponseParser(kProtocolVersion, max - 6));
	auto const parser = createRequestParser(kProtocolVersion, max - 7);
	ASSERT_TRUE(parser);
	EXPECT_EQ(max, parser.unwrap().maxMessageSize());
}

TEST(Parsing, textIsNulFreeUtf8AndBinaryIsOpaque) {
	for (auto const& bytes : std::vector<Bytes>{{0}, {0x80}, {0xc0, 0x80}, {0xe0, 0x80, 0x80},
			{0xed, 0xa0, 0x80}, {0xf4, 0x90, 0x80, 0x80}, {0xff}, {0xe2, 0x82}, {0xc2, 'x'}}) {
		Bytes payload{static_cast<byte>(bytes.size()), 0};
		payload.insert(payload.end(), bytes.begin(), bytes.end());
		EXPECT_FALSE(response(107, payload));
	}
	EXPECT_TRUE(response(107, {0, 0}));
	EXPECT_TRUE(response(107, {9, 0, 0xc2, 0xa2, 0xe2, 0x82, 0xac, 0xf0, 0x9f, 0x8c, 0x8d}));
	EXPECT_TRUE(response(117, {2, 0, 0, 0, 0, 255}));
}

namespace {

Bytes statPayload(bool unixFields, bool withFid) {
	auto const length = unixFields ? 63 : 49;
	auto const offset = withFid ? 4 : 0;
	Bytes payload(offset + 2 + length);
	payload[offset] = length;
	payload[offset + 2] = length - 2;
	return payload;
}

}  // namespace

TEST(Parsing, nestedStatLengths) {
	for (auto const unixFields : {false, true}) {
		auto const version = unixFields ? _9P2000U::kProtocolVersion : kProtocolVersion;
		for (auto const withFid : {false, true}) {
			auto const valid = [&](Bytes const& bytes) {
				return withFid ? request(126, bytes, version).isOk() : response(125, bytes, version).isOk();
			};
			auto payload = statPayload(unixFields, withFid);
			ASSERT_TRUE(valid(payload));
			auto const prefix = withFid ? 4 : 0;
			for (auto const index : {prefix, prefix + 2}) {
				--payload[index];
				EXPECT_FALSE(valid(payload));
				payload[index] += 2;
				EXPECT_FALSE(valid(payload));
				--payload[index];
			}
			payload.erase(payload.begin() + prefix, payload.begin() + prefix + 2);
			EXPECT_FALSE(valid(payload));
		}
	}
}

TEST(Parsing, linuxOpcodeAndDialectBoundaries) {
	auto const version = _9P2000L::kProtocolVersion;
	auto const sync = request(50, {4, 3, 2, 1, 1, 0, 0, 0}, version);
	ASSERT_TRUE(sync);
	auto const& fields = std::get<_9P2000L::Request::FSync>(sync.unwrap());
	EXPECT_EQ(0x01020304U, fields.fid);
	EXPECT_EQ(1U, fields.datasync);
	EXPECT_FALSE(request(50, Bytes(4), version));
	EXPECT_FALSE(request(60, Bytes(10), version));
	EXPECT_FALSE(response(61, {}, version));
	EXPECT_FALSE(request(112, Bytes(5), version));
	EXPECT_FALSE(request(114, Bytes(13), version));
	EXPECT_FALSE(request(124, Bytes(4), version));
	EXPECT_FALSE(request(126, statPayload(true, true), version));
	EXPECT_FALSE(response(107, Bytes(6), version));
	EXPECT_FALSE(response(113, Bytes(17), version));
	EXPECT_FALSE(response(115, Bytes(17), version));
	EXPECT_FALSE(response(125, statPayload(true, false), version));
	EXPECT_FALSE(response(127, {}, version));
	EXPECT_FALSE(request(70, Bytes(10)));
	EXPECT_FALSE(request(102, Bytes(8), version));
	EXPECT_FALSE(request(104, Bytes(12), version));
}

TEST(Parsing, sessionRequiresNoTag) {
	EXPECT_TRUE(request(150, Bytes(8), _9P2000E::kProtocolVersion, 0xffff));
	EXPECT_FALSE(request(150, Bytes(8), _9P2000E::kProtocolVersion, 1));
	EXPECT_FALSE(request(150, Bytes(8), kProtocolVersion, 0xffff));
}

TEST(Writing, preservesFirstErrorAndRollsBackOnlyThisFrame) {
	byte buffer[32]{};
	for (auto capacity = 0U; capacity < 23; ++capacity) {
		ByteWriter output{wrapMemory(buffer)};
		ASSERT_TRUE(output.write(byte{0x55}));
		ASSERT_TRUE(output.limit(capacity + 1));
		RequestWriter writer{output, 42};
		writer << Request::Read{1, 2, 3};
		EXPECT_EQ(1U, output.position());
		auto const result = writer.finish();
		ASSERT_FALSE(result);
		EXPECT_EQ(getCannedError(CannedError::OutputTooSmall), result.getError());
		EXPECT_EQ(0x55, buffer[0]);
	}

	ByteWriter output{wrapMemory(buffer)};
	RequestWriter writer{output};
	writer << Request::Flush{1};
	writer.messageType(116, 0x3412) << Fid{0x01020304} << Solace::uint64{0x05060708} << styxe::size_type{3};
	auto const frame = writer.finish();
	ASSERT_TRUE(frame);
	Bytes const expected{23, 0, 0, 0, 116, 0x12, 0x34, 4, 3, 2, 1, 8, 7, 6, 5, 0, 0, 0, 0, 3, 0, 0, 0};
	EXPECT_EQ(view(expected), frame.unwrap());
	EXPECT_EQ(0x3412, writer.header().tag);
}

TEST(Writing, walkAndSessionLimits) {
	byte buffer[256]{};
	ByteWriter output{wrapMemory(buffer)};

	Response::Walk walk{};
	for (Solace::uint32 i = 0; i < kMaxWalkElements; ++i) {
		ASSERT_TRUE(walk.qids.push_back(Qid{i, 0, 0}));
	}
	EXPECT_TRUE(walk.qids.push_back(Qid{kMaxWalkElements, 0, 0}).isError());
	EXPECT_EQ(kMaxWalkElements, walk.qids.size());

	RequestWriter requestWriter{output};
	auto path = requestWriter << Request::Partial::Walk{1, 2};
	for (auto i = 0; i < 16; ++i)
		path.segment("x");
	ASSERT_TRUE(requestWriter.finish());
	path.segment("y");
	EXPECT_FALSE(requestWriter.finish());
	EXPECT_EQ(0U, output.position());

	RequestWriter session{output, 1};
	session << _9P2000E::Request::Session{};
	EXPECT_FALSE(session.finish());
	EXPECT_EQ(0U, output.position());
}

TEST(Writing, partialBinaryLengthMustFit) {
	byte buffer[13]{};
	ByteWriter output{wrapMemory(buffer)};
	ResponseWriter writer{output};
	auto partial = writer << Response::Partial::Read{};
	auto available = partial.viewRemainder();
	ASSERT_EQ(2U, available.size());
	available.fill(255);
	partial.update(2);
	ASSERT_TRUE(writer.finish());
	EXPECT_EQ(2, buffer[7]);
	partial.update(3);
	EXPECT_FALSE(writer.finish());
	EXPECT_EQ(0U, output.position());
	EXPECT_EQ(0U, partial.viewRemainder().size());

	ResponseWriter another{output};
	auto append = another << Response::Partial::Read{};
	Bytes const segment{1, 2};
	append.data(view(segment));
	ASSERT_TRUE(another.finish());
	append.data(view(segment));
	EXPECT_FALSE(another.finish());
	EXPECT_EQ(0U, output.position());
}

TEST(Writing, invalidTextAndOversizedFields) {
	Bytes buffer(66000);
	ByteWriter output{wrapMemory(buffer.data(), buffer.size())};
	ResponseWriter writer{output};
	writer << Response::Error{StringView{"a\0b", 3}};
	EXPECT_FALSE(writer.finish());
	EXPECT_EQ(0U, output.position());

	Bytes const text(65535, 't');
	ResponseWriter another{output};
	auto partial = another << Response::Partial::Error{};
	partial.string(StringView{view(text)});
	ASSERT_TRUE(another.finish());
	partial.string("x");
	EXPECT_FALSE(another.finish());
	EXPECT_EQ(0U, output.position());

	Stat stat{};
	stat.name = StringView{view(text).slice(0, 65535 - 49)};
	ResponseWriter stats{output};
	stats << Response::Stat{0, stat};
	ASSERT_TRUE(stats.finish());
	output.clear();
	stat.name = StringView{view(text).slice(0, 65536 - 49)};
	stats << Response::Stat{0, stat};
	EXPECT_FALSE(stats.finish());
	EXPECT_EQ(0U, output.position());

	Encoder encoder{output};
	stat.name = StringView{view(text)};
	encoder << stat;
	EXPECT_FALSE(encoder.status());
	EXPECT_EQ(0U, output.position());
}

TEST(Stat, equalityIncludesLastModifierAndUnixFields) {
	Stat base{};
	base.muid = "user";
	EXPECT_NE(Stat{}, base);

	_9P2000U::StatEx original{};
	auto other = original;
	EXPECT_EQ(original, other);
	other.extension = "x";
	EXPECT_NE(original, other);
	other = original;
	other.n_uid = 1;
	EXPECT_NE(original, other);
	other = original;
	other.n_gid = 1;
	EXPECT_NE(original, other);
	other = original;
	other.n_muid = 1;
	EXPECT_NE(original, other);
	other = original;
	other.muid = "user";
	EXPECT_NE(original, other);
}

TEST(Directory, onlyCountCompleteRecords) {
	byte buffer[128]{};
	for (auto const physicalLimit : {false, true}) {
		ByteWriter output{wrapMemory(buffer)};
		ASSERT_TRUE(output.limit(physicalLimit ? 60 : 128));
		ResponseWriter writer{output};
		DirListingWriter entries{writer, physicalLimit ? 128U : 49U, 49};
		ASSERT_TRUE(entries.encode(Stat{}));
		EXPECT_EQ(0U, entries.bytesEncoded());
		ASSERT_TRUE(entries.encode(Stat{}));
		EXPECT_FALSE(entries.encode(Stat{}));
		EXPECT_EQ(49U, entries.bytesEncoded());
		EXPECT_EQ(98U, entries.bytesTraversed());
		auto const frame = writer.finish();
		ASSERT_TRUE(frame);
		EXPECT_EQ(60U, frame.unwrap().size());
		EXPECT_EQ(49, buffer[7]);
		EXPECT_EQ(47, buffer[11]);
	}
	ByteWriter output{wrapMemory(buffer)};
	ResponseWriter writer{output};
	DirListingWriter entries{writer, 100, 1};
	EXPECT_FALSE(entries.encode(Stat{}));
	EXPECT_EQ(0U, entries.bytesEncoded());
}

TEST(Directory, unixFieldsBelongInsideRecord) {
	byte buffer[128]{};
	ByteWriter output{wrapMemory(buffer)};
	ResponseWriter writer{output};
	DirListingWriter entries{writer, 64};
	_9P2000U::StatEx stat{};
	stat.extension = "x";
	stat.n_muid = 0x12345678;
	ASSERT_TRUE(entries.encode(stat));
	ASSERT_TRUE(writer.finish());
	ASSERT_EQ(64U, entries.bytesEncoded());
	EXPECT_EQ(62, buffer[11]);
	EXPECT_EQ(1, buffer[60]);
	EXPECT_EQ('x', buffer[62]);
	EXPECT_EQ(0x78, buffer[71]);
	EXPECT_EQ(0x12, buffer[74]);
	ByteReader data{output.viewWritten().slice(11, output.position())};
	Decoder decoder{data};
	_9P2000U::StatEx decoded{};
	ASSERT_TRUE(decoder >> decoded);
	stat.size = 62;
	EXPECT_EQ(stat, decoded);
	EXPECT_FALSE(data.hasRemaining());
}

TEST(Directory, linuxRequiresCompleteEntries) {
	auto const version = _9P2000L::kProtocolVersion;
	Bytes payload(28);
	payload[0] = 24;
	ASSERT_TRUE(response(41, payload, version));
	payload.push_back(0);
	++payload[0];
	EXPECT_FALSE(response(41, payload, version));
	payload[26] = 1;
	EXPECT_FALSE(response(41, payload, version));
	payload.back() = 'x';
	EXPECT_TRUE(response(41, payload, version));
	byte buffer[128]{};
	ByteWriter output{wrapMemory(buffer)};
	ResponseWriter writer{output};
	writer << _9P2000L::Response::ReadDir{view(payload).slice(4, 28)};
	EXPECT_FALSE(writer.finish());
	EXPECT_EQ(0U, output.position());
}

namespace {

// Literal opcodes and minimal payloads from the wire layouts, independent of
// messageCodeOf(), protocolSize() and the implementation's dispatch tables.
template<typename Writer, typename Message, typename Parse>
void checkWire(StringView version, byte type, Bytes payload, Message const& message, Parse parse) {
	SCOPED_TRACE(static_cast<int>(type));
	Tag const tag = type == 150 || type == 151 ? 0xffff : 42;
	Bytes expected{static_cast<byte>(payload.size() + 7), 0, 0, 0, type, static_cast<byte>(tag),
					static_cast<byte>(tag >> 8)};
	expected.insert(expected.end(), payload.begin(), payload.end());

	byte storage[256]{};
	ByteWriter output{wrapMemory(storage)};
	Writer writer{output, tag};
	std::visit([&](auto const& value) { writer << value; }, message);
	auto const frame = writer.finish();
	ASSERT_TRUE(frame);
	EXPECT_EQ(view(expected), frame.unwrap());

	auto const parsed = parse(type, payload, version, tag);
	ASSERT_TRUE(parsed);
	EXPECT_EQ(message.index(), parsed.unwrap().index());
	payload.push_back(0);
	EXPECT_FALSE(parse(type, payload, version, tag));
	if (payload.size() > 1) {
		payload.resize(payload.size() - 2);
		EXPECT_FALSE(parse(type, payload, version, tag));
	}
}

struct Wire {
	StringView version;

	void send(byte type, Bytes const& payload, RequestMessage const& message) const {
		checkWire<RequestWriter>(version, type, payload, message, request);
	}

	void reply(byte type, Bytes const& payload, ResponseMessage const& message) const {
		checkWire<ResponseWriter>(version, type, payload, message, response);
	}
};

}  // namespace

TEST(WireFormat, common) {
	for (auto const version : {kProtocolVersion, _9P2000U::kProtocolVersion,
								_9P2000E::kProtocolVersion, _9P2000L::kProtocolVersion}) {
		Wire const wire{version};
		wire.send(100, Bytes(6), Request::Version{});
		wire.reply(101, Bytes(6), Response::Version{});
		wire.reply(103, Bytes(13), Response::Auth{});
		wire.reply(105, Bytes(13), Response::Attach{});
		wire.send(108, Bytes(2), Request::Flush{});
		wire.reply(109, Bytes(0), Response::Flush{});
		wire.send(110, Bytes(10), Request::Walk{});
		wire.reply(111, Bytes(2), Response::Walk{});
		wire.send(116, Bytes(16), Request::Read{});
		wire.reply(117, Bytes(4), Response::Read{});
		wire.send(118, Bytes(16), Request::Write{});
		wire.reply(119, Bytes(4), Response::Write{});
		wire.send(120, Bytes(4), Request::Clunk{});
		wire.reply(121, Bytes(0), Response::Clunk{});
		wire.send(122, Bytes(4), Request::Remove{});
		wire.reply(123, Bytes(0), Response::Remove{});
		if (version == _9P2000U::kProtocolVersion || version == _9P2000L::kProtocolVersion) {
			wire.send(102, Bytes(12), _9P2000U::Request::Auth{});
			wire.send(104, Bytes(16), _9P2000U::Request::Attach{});
		} else {
			wire.send(102, Bytes(8), Request::Auth{});
			wire.send(104, Bytes(12), Request::Attach{});
		}

		if (version == _9P2000L::kProtocolVersion)
			continue;

		wire.send(112, Bytes(5), Request::Open{});
		wire.reply(113, Bytes(17), Response::Open{});
		wire.reply(115, Bytes(17), Response::Create{});
		wire.send(124, Bytes(4), Request::Stat{});
		wire.reply(127, Bytes(0), Response::WStat{});
		if (version == _9P2000U::kProtocolVersion) {
			wire.reply(107, Bytes(6), _9P2000U::Response::Error{});
			wire.send(114, Bytes(13), _9P2000U::Request::Create{});
			wire.reply(125, statPayload(true, false), _9P2000U::Response::Stat{});
			wire.send(126, statPayload(true, true), _9P2000U::Request::WStat{});
		} else {
			wire.reply(107, Bytes(2), Response::Error{});
			wire.send(114, Bytes(11), Request::Create{});
			wire.reply(125, statPayload(false, false), Response::Stat{});
			wire.send(126, statPayload(false, true), Request::WStat{});
		}
	}
}

TEST(WireFormat, erlang) {
	Wire const wire{_9P2000E::kProtocolVersion};
	wire.send(150, Bytes(8), _9P2000E::Request::Session{});
	wire.reply(151, Bytes(0), _9P2000E::Response::Session{});
	wire.send(152, Bytes(6), _9P2000E::Request::ShortRead{});
	wire.reply(153, Bytes(4), _9P2000E::Response::ShortRead{});
	wire.send(154, Bytes(10), _9P2000E::Request::ShortWrite{});
	wire.reply(155, Bytes(4), _9P2000E::Response::ShortWrite{});
}

TEST(WireFormat, linuxExtensions) {
	Wire const wire{_9P2000L::kProtocolVersion};
	wire.reply(7, Bytes(4), _9P2000L::Response::LError{});
	wire.send(8, Bytes(4), _9P2000L::Request::StatFS{});
	wire.reply(9, Bytes(60), _9P2000L::Response::StatFS{});
	wire.send(12, Bytes(8), _9P2000L::Request::LOpen{});
	wire.reply(13, Bytes(17), _9P2000L::Response::LOpen{});
	wire.send(14, Bytes(18), _9P2000L::Request::LCreate{});
	wire.reply(15, Bytes(17), _9P2000L::Response::LCreate{});
	wire.send(16, Bytes(12), _9P2000L::Request::Symlink{});
	wire.reply(17, Bytes(13), _9P2000L::Response::Symlink{});
	wire.send(18, Bytes(22), _9P2000L::Request::MkNode{});
	wire.reply(19, Bytes(13), _9P2000L::Response::MkNode{});
	wire.send(20, Bytes(10), _9P2000L::Request::Rename{});
	wire.reply(21, Bytes(0), _9P2000L::Response::Rename{});
	wire.send(22, Bytes(4), _9P2000L::Request::ReadLink{});
	wire.reply(23, Bytes(2), _9P2000L::Response::ReadLink{});
	wire.send(24, Bytes(12), _9P2000L::Request::GetAttr{});
	wire.reply(25, Bytes(153), _9P2000L::Response::GetAttr{});
	wire.send(26, Bytes(60), _9P2000L::Request::SetAttr{});
	wire.reply(27, Bytes(0), _9P2000L::Response::SetAttr{});
	wire.send(30, Bytes(10), _9P2000L::Request::XAttrWalk{});
	wire.reply(31, Bytes(8), _9P2000L::Response::XAttrWalk{});
	wire.send(32, Bytes(18), _9P2000L::Request::XAttrCreate{});
	wire.reply(33, Bytes(0), _9P2000L::Response::XAttrCreate{});
	wire.send(40, Bytes(16), _9P2000L::Request::ReadDir{});
	wire.reply(41, Bytes(4), _9P2000L::Response::ReadDir{});
	wire.send(50, Bytes(8), _9P2000L::Request::FSync{});
	wire.reply(51, Bytes(0), _9P2000L::Response::FSync{});
	wire.send(52, Bytes(31), _9P2000L::Request::Lock{});
	wire.reply(53, Bytes(1), _9P2000L::Response::Lock{});
	wire.send(54, Bytes(27), _9P2000L::Request::GetLock{});
	wire.reply(55, Bytes(23), _9P2000L::Response::GetLock{});
	wire.send(70, Bytes(10), _9P2000L::Request::Link{});
	wire.reply(71, Bytes(0), _9P2000L::Response::Link{});
	wire.send(72, Bytes(14), _9P2000L::Request::MkDir{});
	wire.reply(73, Bytes(13), _9P2000L::Response::MkDir{});
	wire.send(74, Bytes(12), _9P2000L::Request::RenameAt{});
	wire.reply(75, Bytes(0), _9P2000L::Response::RenameAt{});
	wire.send(76, Bytes(10), _9P2000L::Request::UnlinkAt{});
	wire.reply(77, Bytes(0), _9P2000L::Response::UnlinkAt{});
	wire.send(50, {1, 0, 0, 0, 1, 0, 0, 0}, _9P2000L::Request::FSync{1, 1});
	wire.send(70, {2, 0, 0, 0, 3, 0, 0, 0, 1, 0, 'a'}, _9P2000L::Request::Link{2, 3, "a"});
}

TEST(FuzzInput, passesActualBinaryBytesToTarget) {
	std::string const message{"\x07\0\0\0\x6d\xff\xff", 7};
	std::istringstream stream{message};
	Bytes received;
	ASSERT_TRUE(readFuzzInput(stream, [&](byte const* data, std::size_t size) {
		received.assign(data, data + size);
	}));
	EXPECT_EQ(Bytes({7, 0, 0, 0, 109, 255, 255}), received);

	std::istringstream oversized{std::string(kMaxMessageSize + 1, 'a')};
	EXPECT_FALSE(readFuzzInput(oversized, [](byte const*, std::size_t) { FAIL(); }));
}

TEST(Writing, rejectedMessagePreservesPreviousFrame) {
	byte buffer[64]{};
	ByteWriter output{wrapMemory(buffer)};
	ResponseWriter writer{output, 1};
	writer << Response::Flush{};
	ASSERT_TRUE(writer.finish());
	writer << _9P2000E::Response::Session{};
	EXPECT_FALSE(writer.finish());
	EXPECT_EQ(7U, output.position());
	EXPECT_EQ(109, buffer[4]);
	EXPECT_FALSE(response(151, {}, _9P2000E::kProtocolVersion, 1));
}

TEST(Writing, shortWriteRequiresDataEvenWhenEmpty) {
	byte buffer[64]{};
	ByteWriter output{wrapMemory(buffer)};
	RequestWriter incomplete{output};
	incomplete << _9P2000E::Request::Partial::ShortWrite{1} << StringView{"name"};
	EXPECT_FALSE(incomplete.finish());
	EXPECT_EQ(0U, output.position());

	RequestWriter complete{output};
	complete << _9P2000E::Request::Partial::ShortWrite{1} << StringView{"name"} << MemoryView{};
	EXPECT_TRUE(complete.finish());
	EXPECT_EQ(23U, output.position());
}


TEST(Directory, misalignedOffsetRejectsFrame) {
	byte			 bytes[128]{};
	ByteWriter		 out{wrapMemory(bytes)};
	ResponseWriter	 writer{out};
	DirListingWriter listing{writer, 100, 1};
	EXPECT_FALSE(listing.encode(Stat{}));
	EXPECT_TRUE(writer.finish().isError());
	EXPECT_EQ(0U, out.position());
}


TEST(Parsing, builtInDispatchIsShared) {
	EXPECT_LE(sizeof(RequestParser), 3 * sizeof(void*));
	EXPECT_LE(sizeof(ResponseParser), 3 * sizeof(void*));
	auto const aboveWireLimit = Solace::uint64{1} << 32;
	EXPECT_TRUE(createRequestParser(kProtocolVersion, aboveWireLimit).isError());
	EXPECT_TRUE(createResponseParser(kProtocolVersion, aboveWireLimit).isError());
}


TEST(Parsing, wireSizesIncludePrefixesWithoutNarrowing) {
	constexpr auto Max = (std::numeric_limits<styxe::size_type>::max)();
	for (styxe::size_type n = 0; n < headerSize(); ++n) {
		auto const header = MessageHeader{n, 100, 7};
		EXPECT_EQ(getCannedError(CannedError::IllFormedHeader_FrameTooShort), header.tryPayloadSize().getError());
	}
	auto const empty = makeHeaderWithPayload(100, 7, 0);
	EXPECT_EQ(0U, empty.tryPayloadSize().unwrap());
	auto const largest = tryMakeHeaderWithPayload(100, 7, Max - 7);
	ASSERT_TRUE(largest);
	EXPECT_EQ(Max, (*largest).messageSize);
	EXPECT_EQ(Max - 7, (*largest).tryPayloadSize().unwrap());
	EXPECT_FALSE(tryMakeHeaderWithPayload(100, 7, Max - 6));
	EXPECT_EQ(Max, dataFieldSize(Max - 4).unwrap());
	EXPECT_FALSE(dataFieldSize(Max - 3));
	EXPECT_EQ(4U, protocolSize(MemoryView{}).unwrap());
	auto const huge = (std::numeric_limits<Solace::uint64>::max)();
	EXPECT_FALSE(tryMakeHeaderWithPayload(100, 7, huge));
	EXPECT_FALSE(dataFieldSize(huge));
}


TEST(Parsing, customTablesOwnTheirSlotsAndCheckLimits) {
	auto requests	= RequestParseTable{};
	auto responses	= ResponseParseTable{};
	requests[42]	= [](ByteReader&) -> Result<RequestMessage> { return RequestMessage{Request::Flush{19}}; };
	responses[43]	= [](ByteReader&) -> Result<ResponseMessage> { return ResponseMessage{Response::Flush{}}; };
	auto const req	= createCustomRequestParser(0, messageTypeToString, requests);
	auto const resp = createCustomResponseParser(0, messageTypeToString, responses);
	ASSERT_TRUE(req);
	ASSERT_TRUE(resp);
	requests[42]	= nullptr;
	responses[43]	= nullptr;
	auto const copy = *req;
	ByteReader input{MemoryView{}};
	auto const flush = copy.parseRequest({7, 42, 9}, input);
	ASSERT_TRUE(flush);
	EXPECT_EQ(19U, std::get<Request::Flush>(*flush).oldtag);
	EXPECT_TRUE((*resp).parseResponse({7, 43, 9}, input));
	EXPECT_FALSE(copy.parseRequest({7, 41, 9}, input));
	EXPECT_FALSE((*resp).parseResponse({7, 44, 9}, input));
	EXPECT_FALSE(createCustomRequestParser(MaxPayloadSize + 1U, messageTypeToString, requests));
	EXPECT_FALSE(createCustomResponseParser(MaxPayloadSize + 1U, messageTypeToString, responses));
	EXPECT_FALSE(createCustomRequestParser(1, nullptr, requests));
}


TEST(Parsing, rejectedWalkDoesNotConsumeTheCountOrSegments) {
	for (auto const& bytes : {Bytes{2, 0, 1, 0, 'a', 4, 0, 'b'}, Bytes{1, 0, 1, 0, 0xff}, Bytes{17, 0}}) {
		ByteReader reader{view(bytes)};
		Decoder	   decoder{reader};
		WalkPath   path{};
		EXPECT_FALSE(decoder >> path);
		EXPECT_EQ(0U, reader.position());
		EXPECT_TRUE(path.empty());
	}
}


TEST(Directory, explicitStatusDistinguishesCapacityAndOffsets) {
	using Status = DirListingWriter::Status;
	byte bytes[128]{};
	for (auto const limit : {97U, 98U}) {
		ByteWriter		 output{wrapMemory(bytes)};
		ResponseWriter	 writer{output};
		DirListingWriter listing{writer, limit, 49};
		EXPECT_EQ(Status::Skipped, listing.encodeEntry(Stat{}));
		EXPECT_EQ(Status::Written, listing.encodeEntry(Stat{}));
		EXPECT_EQ(limit == 97 ? Status::Full : Status::Written, listing.encodeEntry(Stat{}));
		EXPECT_EQ(limit == 97 ? 49U : 98U, listing.bytesEncoded());
		EXPECT_EQ(49U + listing.bytesEncoded(), listing.bytesTraversed());
		EXPECT_TRUE(writer.finish());
	}
	ByteWriter		 out{wrapMemory(bytes)};
	ResponseWriter	 writer{out};
	DirListingWriter listing{writer, 100, 50};
	EXPECT_EQ(Status::Skipped, listing.encodeEntry(Stat{}));
	EXPECT_EQ(Status::Invalid, listing.encodeEntry(Stat{}));
	EXPECT_EQ(getCannedError(CannedError::InvalidDirectoryEntry), writer.finish().getError());
	EXPECT_EQ(0U, out.position());
}


TEST(Directory, encodingFailureRollsBackEvenAfterACompleteEntry) {
	byte			 bytes[128]{};
	ByteWriter		 out{wrapMemory(bytes)};
	ResponseWriter	 writer{out};
	DirListingWriter listing{writer, 120};
	EXPECT_EQ(DirListingWriter::Status::Written, listing.encodeEntry(Stat{}));
	auto invalid = Stat{};
	invalid.name = StringView{"\xff", 1};
	EXPECT_EQ(DirListingWriter::Status::Invalid, listing.encodeEntry(invalid));
	EXPECT_EQ(getCannedError(CannedError::InvalidString), writer.finish().getError());
	EXPECT_EQ(0U, out.position());

	static char name[StringView::MaxSize];
	invalid.name = StringView{name, sizeof(name)};
	EXPECT_FALSE(DirListingWriter::trySizeStat(invalid));
}


TEST(Parsing, invalidStatLeavesReaderAtRecordBoundary) {
	for (auto const length : {0, 1, 2}) {
		byte	   bytes[] = {0xff, static_cast<byte>(length), 0, 0xff};
		ByteReader input{wrapMemory(bytes)};
		input.advance(1);
		Decoder decoder{input};
		Stat	stat{};
		EXPECT_FALSE(decoder >> stat);
		EXPECT_EQ(1U, input.position());
	}
}


TEST(Writing, rejectInvalidWireSizesBeforeWriting) {
	byte	   bytes[32]{};
	ByteWriter output{wrapMemory(bytes)};
	Encoder	   encoder{output};
	encoder << MessageHeader{6, 100, 0};
	EXPECT_EQ(getCannedError(CannedError::IllFormedHeader_FrameTooShort), encoder.status().getError());
	EXPECT_EQ(0U, output.position());

	constexpr Solace::uint64 Limit = Solace::uint64{1} << 32;
	for (auto const count : {Limit - 11, Limit, Limit + 1}) {
		ResponseWriter writer{output};
		auto		   partial = writer << Response::Partial::Read{};
		partial.update(count);
		EXPECT_EQ(getCannedError(CannedError::InvalidMessageSize), writer.finish().getError());
		EXPECT_EQ(0U, output.position());
	}
}
