# libstyxe

[![Unit tests](https://github.com/abbyssoul/libstyxe/actions/workflows/ci.yml/badge.svg)](https://github.com/abbyssoul/libstyxe/actions/workflows/ci.yml)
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
#include <styxe/styxe.hpp>

int main() {
	// Client proposes 9P2000.L and an 8 KiB maximum message size.
	constexpr auto msize = styxe::size_type{8192};
	Solace::byte storage[msize]{};
	Solace::ByteWriter output{Solace::wrapMemory(storage)};
	styxe::RequestWriter writer{output, styxe::kNoTag};
	writer << styxe::Request::Version{msize, styxe::_9P2000L::kProtocolVersion};

	// Pass the encoded bytes straight to the server in memory.
	auto const frame = writer.finish();
	if (!frame) {
		return 1;
	}
	Solace::ByteReader input{frame.unwrap()};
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
Here, `storage` has room for 8 KiB, and the returned frame contains **21 bytes**.
Those are the bytes your transport would send. On receipt, wrap one complete message in a
`Solace::ByteReader`.

**Check `finish()` before sending.** It returns a view of the current frame or the first encoding
error. A failed message is rolled back to its starting position. Create a fresh writer after an error.
When using a raw `Encoder`, check `status()` and discard incomplete output yourself.

**Keep the buffer alive.** Parsed strings and byte ranges can refer to the input buffer. Finish using
those views before you overwrite or release the buffer. For asynchronous sends, keep the output bytes
intact until the send completes.

**Sending file data separately?** Use `encodeReadResponsePrefix` for an 11-byte `Rread` prefix
or `encodeWriteRequestPrefix` for a 23-byte `Twrite` prefix. Send the returned bytes followed
by exactly the declared payload. The peer sees a standard 9P frame. See
[detached payloads with TCP and kTLS](docs/detached-payloads.md) for a Linux `sendfile()` example.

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

Built-in parsers share immutable dispatch tables. For your own table use `createCustomRequestParser`
or `createCustomResponseParser` in place of direct construction. Each custom parser owns its table.
Rebuild consumers after upgrading because the parser layout changed.

For untrusted sizes use `tryMakeHeaderWithPayload`, `MessageHeader::tryPayloadSize` and
`dataFieldSize`. The latter includes the four-byte count. Like `protocolSize(MemoryView)`, it
returns a `Result`. For directory listings, `DirListingWriter::encodeEntry` returns `Skipped`,
`Written`, `Full` or `Invalid`. Stop on either of the last two and check `finish()` before sending.
Invalid entries roll back the response.

For a byte stream, a single read can contain part of a message or several messages together.

Use `readFrame(reader, msize)` to consume one frame and borrow its payload. On `NotEnoughData`
retain the bytes and retry with more input. Any error leaves the cursor unchanged. Pass a reader
over the returned payload and the returned header to the appropriate parser. Keep the underlying
storage alive and unchanged for as long as any decoded view is in use.

If framing manually, follow these steps.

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

See [examples and fuzz testing](docs/examples.md) for corpus generation and replay.

## Wire compatibility

- The parsers require exactly one complete payload, NUL-free UTF-8 strings and at most 16 walk
  elements. File data remains binary. Linux directory replies must contain complete entries.
- `Rstat` and `Twstat` include both byte counts. Writers calculate them from the fields.
  In base and Unix `Response::Stat`, the outer count is now named `statSize` (formerly `dummySize`).
- 9P2000.L uses link opcodes 70 and 71, and `Tfsync` includes a 32-bit `datasync` field that defaults
  to zero. Use the Linux operations for opening, creating, metadata and errors. The parser accepts
  only the operations listed in the [Linux protocol](docs/9p2000.L.txt).
- 9P2000.e session requests and replies use `kNoTag`. The application must send a session request
  immediately after successful version negotiation if it wants to restore a session.

## Build and test

CI tests Linux and macOS. Windows builds are experimental. The Make wrapper uses Bash.
Use a C++17 compiler, Git, CMake 3.15 or later, Make, Ninja and **Conan 2**.
If you need Conan, install it in a Python virtual environment with
`python -m pip install conan==2.34.0`. Run `conan profile detect` once if you have no default
profile. Check that `conan profile show` matches the compiler you intend to use.

Export [libsolace](https://github.com/abbyssoul/libsolace) first. The minimum supported version and
default CI input are v0.5.1. For local edits, substitute `DEPS_SOURCE=.. bash ci/export-deps.sh`
to export the sibling checkout.

```sh
bash ci/export-deps.sh
./configure
make
make test
make examples
```

The Make wrapper then installs dependencies with Conan, building libsolace from source, and configures
CMake in `build/Release`. Pass extra Conan arguments with `CONAN_FLAGS`, for example
`make CONAN_FLAGS='-c "libsolace/*:tools.build:skip_test=True"' test`, and select another C++ standard
with `make CPPSTD=23 test`.

For a separate build in `build/Debug`, run `./configure --enable-debug --enable-sanitizer` followed
by `make test`. Use `./configure --conan-profile=<name>` to select another host profile.
Run `make doc` to generate the API reference with Doxygen.

## Releases

[GitHub Releases](https://github.com/abbyssoul/libstyxe/releases) hosts tagged source archives and
Linux and macOS bundles. Each binary bundle includes the static libraries, headers and licenses for
libstyxe and libsolace. See [release automation](docs/releases.md) for the tag format, package checks
and ConanCenter review process.

## Build a Conan package

To build the library, run the unit suite and verify the installed package with a
[consumer project](test_package/), run these commands from the repository root.

```sh
bash ci/export-deps.sh
conan create . -s compiler.cppstd=17 --build=missing
```

Use `-o 'libstyxe/*:shared=True'` for a shared library. A consumer using Conan's `CMakeDeps`
can include `<styxe/styxe.hpp>` and link the imported target, which also supplies libsolace.

```cmake
cmake_minimum_required(VERSION 3.15)
project(consumer LANGUAGES CXX)
find_package(libstyxe CONFIG REQUIRED)
add_executable(example example.cpp)
target_link_libraries(example PRIVATE libstyxe::libstyxe)
```

Save the example above as `example.cpp`. It exits successfully without printing output.
For a standalone installation run `./configure --enable-pkgconfig --prefix=/your/prefix` then
`make install`. Include both installation prefixes for libstyxe and libsolace in `CMAKE_PREFIX_PATH`
or their pkg-config directories in `PKG_CONFIG_PATH`. Check with `pkg-config --modversion libstyxe`.

The checkout version comes from the latest reachable tag plus commit count and hash when ahead.
Explicit Conan versions and release archives preserve prerelease suffixes in `getVersionString()`.
`getVersion()` returns the numeric core. These are library versions, separate from 9P dialect IDs.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for the patch workflow and [coding conventions](docs/coding_convention.md)
for the project's C++ style. Run `make codecheck` with cpplint and Cppcheck installed before
submitting code changes. The [libsolace refresh notes](docs/libsolace-notes.md) cover checked input and
possible improvements to the underlying buffer and string APIs.

## License

libstyxe is distributed under the [Apache License 2.0](LICENSE).
