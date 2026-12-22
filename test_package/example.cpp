#include <styxe/messageParser.hpp>
#include <styxe/version.hpp>

#include <cstring>

int
main(int argc, char** argv) {
	auto const& version = styxe::getVersion();
	if (argc != 2 || std::strcmp(argv[1], STYXE_VERSION_STRING) != 0 ||
		styxe::getVersionString() != STYXE_VERSION_STRING || version.majorNumber != STYXE_VERSION_MAJOR ||
		version.minorNumber != STYXE_VERSION_MINOR || version.patchNumber != STYXE_VERSION_BUILD ||
		Solace::Version{0, 5, 1} > Solace::getBuildVersion())
		return 2;

	auto const maxPayload = styxe::kMaxMessageSize - styxe::headerSize();
	auto const parser = styxe::createRequestParser(styxe::kProtocolVersion, maxPayload);

	return (parser && parser.unwrap().maxMessageSize() == styxe::kMaxMessageSize) ? 0 : 1;
}
