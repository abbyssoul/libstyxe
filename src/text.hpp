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
#ifndef STYXE_INTERNAL_TEXT_HPP
#define STYXE_INTERNAL_TEXT_HPP

#include <solace/memoryView.hpp>

namespace styxe {

/// Accept Unicode scalar values in shortest-form UTF-8, excluding NUL.
inline bool isValidText(Solace::MemoryView bytes) noexcept {
	unsigned remaining = 0;
	auto low = 0x80;
	auto high = 0xbf;
	for (auto const b : bytes) {
		if (remaining) {
			if (b < low || b > high)
				return false;

			--remaining;
			low = 0x80;
			high = 0xbf;
		} else if (b == 0) {
			return false;
		} else if (b < 0x80) {
			continue;
		} else if (b >= 0xc2 && b <= 0xdf) {
			remaining = 1;
		} else if (b >= 0xe0 && b <= 0xef) {
			remaining = 2;
			if (b == 0xe0) low = 0xa0;  // Overlong sequence
			if (b == 0xed) high = 0x9f;  // Surrogate
		} else if (b >= 0xf0 && b <= 0xf4) {
			remaining = 3;
			if (b == 0xf0) low = 0x90;
			if (b == 0xf4) high = 0x8f;  // Beyond U+10FFFF
		} else {
			return false;
		}
	}

	return remaining == 0;
}

}  // namespace styxe
#endif  // STYXE_INTERNAL_TEXT_HPP
