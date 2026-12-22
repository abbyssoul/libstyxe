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

#include "styxe/decoder.hpp"
#include "styxe/errorDomain.hpp"
#include "text.hpp"


using namespace Solace;
using namespace styxe;


Solace::Result<Decoder&, Error>
styxe::operator>> (Decoder& decoder, uint8& dest) {
	auto result = decoder.buffer().readLE(dest);
	if (!result) return result.moveError();

	return Solace::Result<Decoder&, Error>{types::okTag, decoder};
}


Solace::Result<Decoder&, Error>
styxe::operator>> (Decoder& decoder, uint16& dest) {
	auto result = decoder.buffer().readLE(dest);
	if (!result) return result.moveError();

	return Solace::Result<Decoder&, Error>{types::okTag, decoder};
}

Solace::Result<Decoder&, Error>
styxe::operator>> (Decoder& decoder, uint32& dest) {
	auto result = decoder.buffer().readLE(dest);
	if (!result) return result.moveError();

	return Solace::Result<Decoder&, Error>{types::okTag, decoder};
}

Solace::Result<Decoder&, Error>
styxe::operator>> (Decoder& decoder, uint64& dest) {
	auto result = decoder.buffer().readLE(dest);
	if (!result) return result.moveError();

	return Solace::Result<Decoder&, Error>{types::okTag, decoder};
}

Solace::Result<Decoder&, Error>
styxe::operator>> (Decoder& decoder, StringView& dest) {
	auto& buffer = decoder.buffer();
	var_datum_size_type size{};
	auto count = buffer.readLE(size);
	if (!count)
		return count.moveError();
	if (size > buffer.remaining())
		return getCannedError(CannedError::NotEnoughData);

	auto const bytes = buffer.viewRemaining().slice(0, size);
	if (!isValidText(bytes))
		return getCannedError(CannedError::InvalidString);

	buffer.advance(size);
	dest = StringView{bytes};

	return Solace::Result<Decoder&, Error>{types::okTag, decoder};
}


Solace::Result<Decoder&, Error>
styxe::operator>> (Decoder& decoder, MemoryView& data) {
	auto& buffer = decoder.buffer();
	size_type size{};
	auto count = buffer.readLE(size);
	if (!count)
		return count.moveError();
	if (size > buffer.remaining())
		return getCannedError(CannedError::NotEnoughData);

	data = buffer.viewRemaining().slice(0, size);
	buffer.advance(size);

	return Solace::Result<Decoder&, Error>{types::okTag, decoder};
}


Solace::Result<Decoder&, Error>
styxe::operator>> (Decoder& decoder, WalkPath& path) {
	auto& buffer = decoder.buffer();
	auto				probe  = ByteReader{buffer.viewRemaining()};
	WalkPath::size_type count{};
	auto				result = probe.readLE(count);
	if (!result) {
		return result.moveError();
	}
	if (count > kMaxWalkElements) {
		return getCannedError(CannedError::TooManyWalkElements);
	}

	auto names = makeVariableSpan<StringView, var_datum_size_type, EncoderType::LittleEndian>(probe, count);
	if (!names) {
		return getCannedError(CannedError::NotEnoughData);
	}
	for (auto const name : *names) {
		if (!isValidText(name.view())) {
			return getCannedError(CannedError::InvalidString);
		}
	}
	// Commit only the path, leaving any following Tswrite data in the caller's reader.
	buffer.advance(probe.position());
	path = *names;

	return Solace::Result<Decoder&, Error>{types::okTag, decoder};
}
