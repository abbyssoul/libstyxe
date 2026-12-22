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
#ifndef STYXE_INTERNAL_STAT_HELPER_HPP
#define STYXE_INTERNAL_STAT_HELPER_HPP

#include "styxe/9p2000u.hpp"
#include "parse_helper.hpp"
#include "write_helper.hpp"

#include <limits>

namespace styxe {

// Directory entries have only the inner count. Unix fields belong inside it.
template<typename T, typename... Extra>
Encoder& writeStat(Encoder& encoder, T const& stat, Extra const&... extra) {
	auto const length = protocolSize(stat) - sizeof(stat.size);
	if (length > std::numeric_limits<var_datum_size_type>::max())
		return encoder.fail(CannedError::InvalidStatSize);

	encoder << static_cast<var_datum_size_type>(length)
			<< stat.type << stat.dev << stat.qid << stat.mode << stat.atime << stat.mtime << stat.length
			<< stat.name << stat.uid << stat.gid << stat.muid;
	return (encoder << ... << extra);
}

template<typename T, typename... Extra>
Result<Decoder&> readStat(Decoder& decoder, T& stat, Extra&... extra) {
	auto& data = decoder.buffer();
	auto  probe = Solace::ByteReader{data.viewRemaining()};
	if (!probe.readLE(stat.size))
		return getCannedError(CannedError::InvalidStatSize);

	auto record = probe.readExact(stat.size);
	if (!record)
		return getCannedError(CannedError::InvalidStatSize);

	auto result = decode(*record, stat.type, stat.dev, stat.qid, stat.mode, stat.atime, stat.mtime, stat.length,
						 stat.name, stat.uid, stat.gid, stat.muid, extra...);
	if (!result)
		return result.moveError();
	if ((*record).hasRemaining())
		return getCannedError(CannedError::InvalidStatSize);

	data.advance(probe.position());
	return Result<Decoder&>{Solace::types::okTag, decoder};
}

// Rstat and Twstat carry a second count that includes the inner count itself.
template<typename Writer, typename Message, typename T, typename... Prefix>
Writer& encodeStatMessage(Writer& writer, Message const& message, T const& stat, Prefix... prefix) {
	auto const length = protocolSize(stat);
	if (length > std::numeric_limits<var_datum_size_type>::max()) {
		writer.rejectMessage(CannedError::InvalidStatSize);
		return writer;
	}
	return encode(writer, message, prefix..., static_cast<var_datum_size_type>(length), stat);
}

template<typename T, typename... Prefix>
Result<Solace::ByteReader&>
decodeStatMessage(Solace::ByteReader& data, var_datum_size_type& length, T& stat, Prefix&... prefix) {
	auto result = decode(data, prefix..., length, stat);
	if (result && length != sizeof(stat.size) + stat.size)
		return getCannedError(CannedError::InvalidStatSize);

	return result;
}

}  // namespace styxe
#endif  // STYXE_INTERNAL_STAT_HELPER_HPP
