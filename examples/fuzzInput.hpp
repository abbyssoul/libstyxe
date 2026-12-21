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
#ifndef STYXE_EXAMPLES_FUZZINPUT_HPP
#define STYXE_EXAMPLES_FUZZINPUT_HPP

#include "styxe/9p2000.hpp"

#include <istream>
#include <vector>

namespace styxe {

// One input is one frame. Read one extra byte to detect oversized files.
template<typename Test>
bool readFuzzInput(std::istream& input, Test test) {
	std::vector<Solace::byte> bytes(kMaxMessageSize + 1);
	input.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
	if (input.bad() || (input.fail() && !input.eof()) || input.gcount() > kMaxMessageSize)
		return false;

	test(bytes.data(), static_cast<std::size_t>(input.gcount()));
	return true;
}

}  // namespace styxe
#endif  // STYXE_EXAMPLES_FUZZINPUT_HPP
