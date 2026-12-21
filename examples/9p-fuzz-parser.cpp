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
#include "fuzzInput.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace Solace;
using namespace styxe;

namespace {

template<typename Writer, typename Message>
void checkFrame(MemoryView input, ByteReader const& reader, Tag tag, Message const& message) {
	if (reader.hasRemaining())
		std::abort();

	std::vector<byte> storage(input.size());
	ByteWriter output{wrapMemory(storage.data(), storage.size())};
	Writer writer{output, tag};
	std::visit([&writer](auto const& value) { writer << value; }, message);

	auto const frame = writer.finish();
	if (!frame || frame.unwrap() != input)
		std::abort();
}

}  // namespace


extern "C"
int LLVMFuzzerTestOneInput(uint8_t const* data, std::size_t size) {
	if (size > kMaxMessageSize)
		return 0;

	auto const input = wrapMemory(data, size);
	ByteReader reader{input};
	auto const parsed = parseMessageHeader(reader);
	if (!parsed)
		return 0;

	auto const header = parsed.unwrap();
	auto const limit = kMaxMessageSize - headerSize();
	for (auto const version : {kProtocolVersion, _9P2000U::kProtocolVersion,
								_9P2000E::kProtocolVersion, _9P2000L::kProtocolVersion}) {
		ByteReader payload{reader.viewRemaining()};
		if (header.type % 2 == 0) {
			auto const parser = createRequestParser(version, limit);
			auto const request = parser.unwrap().parseRequest(header, payload);
			if (request)
				checkFrame<RequestWriter>(input, payload, header.tag, request.unwrap());
		} else {
			auto const parser = createResponseParser(version, limit);
			auto const response = parser.unwrap().parseResponse(header, payload);
			if (response)
				checkFrame<ResponseWriter>(input, payload, header.tag, response.unwrap());
		}
	}
	return 0;
}


#if defined(__AFL_COMPILER)
int main() {
#if defined(__AFL_LOOP)
	while (__AFL_LOOP(1000))
#endif
	{
		std::cin.clear();
		readFuzzInput(std::cin, LLVMFuzzerTestOneInput);
	}
	return EXIT_SUCCESS;
}
#elif !defined(STYXE_LIBFUZZER)
int main(int argc, char const* argv[]) {
	if (argc < 2) {
		std::cerr << "Usage: " << argv[0] << " <input file>...\n";
		return EXIT_FAILURE;
	}

	for (auto i = 1; i < argc; ++i) {
		std::ifstream input{argv[i], std::ios::binary};
		if (!input || !readFuzzInput(input, LLVMFuzzerTestOneInput)) {
			std::cerr << "Cannot read " << argv[i] << " as one frame of at most " << kMaxMessageSize << " bytes\n";
			return EXIT_FAILURE;
		}
	}
	return EXIT_SUCCESS;
}
#endif
