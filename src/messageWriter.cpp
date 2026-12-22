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

#include "styxe/messageWriter.hpp"
#include "text.hpp"

#include <limits>


using namespace Solace;
using namespace styxe;


void MessageWriterBase::updateMessageSize() {
	auto& buffer = _encoder.buffer();
	auto const end = buffer.position();
	if (end < _pos || end - _pos < headerSize() || end - _pos > std::numeric_limits<size_type>::max())
		_encoder.fail(CannedError::InvalidMessageSize);

	if (_encoder.ok() && _header.messageSize != end - _pos) {
		_header.messageSize = static_cast<size_type>(end - _pos);
		_encoder.patch(_pos, _header.messageSize);
	}

	if (!_encoder.ok())
		buffer.position(_pos);
}


styxe::Result<MemoryView>
MessageWriterBase::finish() {
	if (_pendingData)
		_encoder.fail(CannedError::InvalidMessageSize);
	updateMessageSize();
	auto result = _encoder.status();
	if (!result)
		return result.moveError();

	auto const& buffer = _encoder.buffer();
	return Ok(buffer.viewWritten().slice(_pos, buffer.position()));
}


void
PartialPathWriter::segment(StringView value) {
	auto& encoder = _writer.encoder();
	if (_nSegments >= kMaxWalkElements)
		encoder.fail(CannedError::TooManyWalkElements);

	encoder << value;
	if (encoder.ok())
		encoder.patch(_segmentsPos, ++_nSegments);

	_writer.updateMessageSize();
}


MutableMemoryView
PartialDataWriter::viewRemainder() {
	auto& encoder = _writer.encoder();
	return encoder.ok() ? encoder.buffer().viewRemaining() : MutableMemoryView{};
}


bool
PartialDataWriter::fitsFrame(uint64 dataSize) const noexcept {
	auto const field = dataFieldSize(dataSize);
	return field && _segmentsPos >= _writer._pos &&
		   _segmentsPos - _writer._pos <= (std::numeric_limits<size_type>::max)() - *field;
}


MessageWriterBase&
PartialDataWriter::update(uint64 dataSize) {
	auto& encoder = _writer.encoder();
	auto& buffer = encoder.buffer();
	if (encoder.ok()) {
		auto const start = _segmentsPos + sizeof(_dataSize);
		if (!fitsFrame(dataSize)) {
			encoder.fail(CannedError::InvalidMessageSize);
		} else if (start > buffer.limit() || dataSize > buffer.limit() - start || !buffer.position(start + dataSize)) {
			encoder.fail(CannedError::OutputTooSmall);
		} else {
			_dataSize = static_cast<size_type>(dataSize);
			encoder.patch(_segmentsPos, _dataSize);
		}
	}
	_writer.updateMessageSize();

	return _writer;
}


MessageWriterBase&
PartialDataWriter::data(MemoryView value) {
	auto& encoder = _writer.encoder();
	if (value.size() > (std::numeric_limits<size_type>::max)() - _dataSize || !fitsFrame(_dataSize + value.size())) {
		encoder.fail(CannedError::InvalidMessageSize);
	} else {
		encoder.writeBytes(value);
		if (encoder.ok())
			_dataSize += static_cast<size_type>(value.size());
		encoder.patch(_segmentsPos, _dataSize);
	}
	_writer.updateMessageSize();

	return _writer;
}


MessageWriterBase&
PartialStringWriter::string(StringView value) {
	auto& encoder = _writer.encoder();
	if (value.size() > std::numeric_limits<var_datum_size_type>::max() - _dataSize ||
			!isValidText(value.view())) {
		encoder.fail(CannedError::InvalidString);
	} else {
		encoder.writeBytes(value.view());
		if (encoder.ok())
			_dataSize += value.size();
		encoder.patch(_segmentsPos, _dataSize);
	}
	_writer.updateMessageSize();

	return _writer;
}


RequestWriter&
PathDataWriter::data(Solace::MemoryView value) {
	if (!_writer._pendingData)
		_writer.encoder().fail(CannedError::InvalidMessageSize);
	_writer._pendingData = false;
	_writer.encoder() << value;
	_writer.updateMessageSize();

	return _writer;
}



PartialPathWriter&&
styxe::operator<< (PartialPathWriter&& writer, StringView segment) {
	writer.segment(segment);
	return mv(writer);
}
