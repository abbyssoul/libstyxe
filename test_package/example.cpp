#include <styxe/messageParser.hpp>

int main() {
	auto const maxPayload = styxe::kMaxMessageSize - styxe::headerSize();
	auto const parser = styxe::createRequestParser(styxe::kProtocolVersion, maxPayload);

	return (parser && parser.unwrap().maxMessageSize() == styxe::kMaxMessageSize) ? 0 : 1;
}
