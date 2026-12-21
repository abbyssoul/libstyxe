# libstyxe

[![Unit tests](https://github.com/abbyssoul/libstyxe/actions/workflows/unit-test.yml/badge.svg)](https://github.com/abbyssoul/libstyxe/actions/workflows/unit-test.yml)
[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE)

**libstyxe is a [Sans-I/O](https://sans-io.readthedocs.io/) implementation of the 9P2000 file protocol
for C++17 and later.** It encodes requests and responses into byte buffers and parses them back into
C++ values. It also supports the 9P2000.u, 9P2000.L and 9P2000.e extensions.

9P lets a server expose files, devices and services as a file tree. A client can navigate that tree,
open files and exchange data using 9P messages.

**Your application handles all I/O.** You can use blocking sockets, an asynchronous event loop, a pipe
or a recording on disk. libstyxe never opens a connection, reads a file or schedules I/O.

## Supported protocols

| Version | Message support | Version constant in `styxe` |
| --- | --- | --- |
| [9P2000](docs/9p2000.txt) | Plan 9 file operations, from attaching and walking a tree to reading and writing files | `kProtocolVersion` |
| [9P2000.u](include/styxe/9p2000u.hpp) | Unix extensions for numeric user and group IDs, file metadata and errors | `_9P2000U::kProtocolVersion` |
| [9P2000.L](docs/9p2000.L.txt) | Linux operations including directory reads, extended attributes and file locks | `_9P2000L::kProtocolVersion` |
| [9P2000.e](docs/9p2000.e.txt) | Erlang extensions for session recovery and single-request file reads and writes | `_9P2000E::kProtocolVersion` |

## Try it in memory

A 9P session begins with a `Tversion` request. The client proposes a protocol version and a maximum
message size (`msize`). This example encodes the request and passes the same bytes directly to the
server-side parser. It returns zero when both fields match.

```cpp
#include <array>
#include <styxe/styxe.hpp>

int main() {
	// Client proposes 9P2000.L and an 8 KiB maximum message size.
	constexpr auto msize = styxe::size_type{8192};
	Solace::byte storage[msize]{};
	Solace::ByteWriter output{Solace::wrapMemory(storage)};
	styxe::RequestWriter writer{output, styxe::kNoTag};
	writer << styxe::Request::Version{msize, styxe::_9P2000L::kProtocolVersion};

	// Pass the encoded bytes straight to the server in memory.
	auto const frame = output.viewWritten();
	Solace::ByteReader input{frame};
	auto const header = styxe::parseMessageHeader(input);
	if (!header) {
		return 1;
	}

	auto const request = styxe::parseVersionRequest(header.unwrap(), input, msize);
	if (!request) {
		return 1;
	}

	auto const& version = request.unwrap();

	return (version.msize == msize && version.version == styxe::_9P2000L::kProtocolVersion) ? 0 : 1;
}
```

The [libsolace](https://github.com/abbyssoul/libsolace) reader and writer use memory you supply.
Here, `storage` has room for 8 KiB, but `output.viewWritten()` contains just **21 bytes**.
Those are the bytes your transport would send. On receipt, wrap one complete message in a
`Solace::ByteReader`.

**Keep the buffer alive.** Parsed strings and byte ranges can refer to the input buffer. Finish using
those views before you overwrite or release the buffer. For asynchronous sends, keep the output bytes
intact until the send completes.

## Integrate with your I/O loop

Your application handles version negotiation and tracks outstanding request tags. The server decides
how to serve file operations. Once the peers agree on a version and `msize`, create the parser for
your side of the connection.

| Your role | Send with | Receive with |
| --- | --- | --- |
| Client | `RequestWriter` | `createResponseParser` → `parseResponse` |
| Server | `ResponseWriter` | `createRequestParser` → `parseRequest` |

The parser factories take the version string and **maximum payload size**. The negotiated `msize`
includes the seven-byte header. Check that `msize >= styxe::headerSize()` before passing
`msize - styxe::headerSize()` to either factory.

For a byte stream, a single read can contain part of a message or several messages together.

1. Buffer the first four bytes and read the little-endian message size. Reject sizes below
   `styxe::headerSize()` or above the negotiated `msize`.
2. Wait for that many bytes in total. Give the reader exactly one message, retaining any extra bytes
   for the next one.
3. Call `styxe::parseMessageHeader(reader)`, then pass the parsed header and the same reader to
   `parseRequest` or `parseResponse`. Check each `Result` before accessing its value.

See the [parser API](include/styxe/messageParser.hpp) and [writer API](include/styxe/messageWriter.hpp)
for the full interfaces. The [9pdecode example](examples/9pdecode.cpp) reads messages from files or
standard input. The [corpus generator](examples/9p-corpus.cpp) and [fuzz harness](examples/9p-fuzz-parser.cpp)
show how to exercise the protocol without a server.

## Build and test

The repository build uses a C++17 compiler, CMake 3.12 or later, Make, Ninja and **Conan 1.x**.
The [Conan recipe](conanfile.py) requires `libsolace/0.4.1@abbyssoul/stable` and GoogleTest
(`gtest/1.10.0`). Make sure your Conan cache or configured remotes can supply both packages.

```sh
./configure
make
make test
make examples
```

For a debug build with sanitizers, use `./configure --enable-debug --enable-sanitizer` before `make`.
Run `make doc` to generate the API reference with Doxygen.

To use libstyxe in another project, include `<styxe/styxe.hpp>` and link against `styxe` and
`solace`. The repository also includes a [Conan consumer example](test_package/).

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for the patch workflow and [coding conventions](docs/coding_convention.md)
for the project's C++ style. Run `make codecheck` before submitting code changes.

## License

libstyxe is distributed under the [Apache License 2.0](LICENSE).
