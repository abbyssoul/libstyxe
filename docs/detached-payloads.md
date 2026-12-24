# Sending 9P file data separately

When the payload is already in a file or a separate memory buffer, encode just
the bytes preceding it. The application sends the prefix and the payload as
one ordinary 9P frame. No extension, special parser or Linux dependency is
required in libstyxe. For data already in your message buffer, the existing
`ResponseWriter` and `RequestWriter` APIs still work.

| Operation | Prefix on the wire | Payload to send next |
| --- | --- | --- |
| Server replies to `Tread` | `size[4] Rread[1] tag[2] count[4]` | Exactly `count` bytes from the requested offset |
| Client sends `Twrite` | `size[4] Twrite[1] tag[2] fid[4] offset[8] count[4]` | Exactly `count` bytes to write at the destination offset |

Pass the **full negotiated `msize`** to both functions. Each checks that the
prefix and count together fit that limit before converting the 64-bit count
to the 32-bit wire field. Failure returns `InvalidMessageSize`. A successful
result owns its fixed-size `Solace::ByteBuffer` inline. Its `data()` view
borrows those bytes. Keep the buffer alive until the transport releases it.
The prefix is ready to send without a writer or a call to `finish()`.

## Server example with Linux TCP

Choose the actual reply count before committing the first byte. For a stable
regular file, bound it by the requested count, bytes available at the offset
and `msize - ReadResponsePrefix::capacity()`. Check the lower bound on `msize`
before subtracting and handle offsets at or past EOF as zero available bytes.
Respect the export's I/O limits. With `msize = 8192`, at most 8181 bytes fit.
At EOF send the 11-byte prefix alone.

This blocking example assumes a readable, stable file region, an offset and end
representable by `off_t`, a process policy for `SIGPIPE`, and exclusive access to
the socket's output for the entire frame. The caller handles authorization, fid
lookup and count selection. On an I/O failure close the connection, since part
of the announced frame may already be on the wire.

```cpp
#include "styxe/styxe.hpp"

#include <solace/posixErrorDomain.hpp>

#include <cerrno>
#include <sys/sendfile.h>
#include <sys/socket.h>

[[nodiscard]]
styxe::Result<void>
sendReadReply(int socketFd, int fileFd, off_t offset, styxe::Tag tag,
			  styxe::size_type count, styxe::size_type msize) noexcept {
	auto maybePrefix = styxe::encodeReadResponsePrefix(tag, count, msize);
	if (!maybePrefix) {
		return maybePrefix.moveError();
	}

	auto const& prefix = maybePrefix.unwrap();
	auto bytes = prefix.data();
	while (bytes.size() != 0) {
		auto const sent = send(socketFd, bytes.dataAddress(), bytes.size(), count ? MSG_MORE : 0);
		if (sent < 0 && errno == EINTR) {
			continue;
		}
		if (sent <= 0) {
			return Solace::makeSystemError(sent < 0 ? errno : EIO, "send()");
		}
		bytes = bytes.slice(Solace::narrow_cast<Solace::MemoryView::size_type>(sent), bytes.size());
	}

	while (count != 0) {
		auto const sent = sendfile(socketFd, fileFd, &offset, count);
		if (sent < 0 && errno == EINTR) {
			continue;
		}
		if (sent <= 0) {
			return Solace::makeSystemError(sent < 0 ? errno : EIO, "sendfile()");
		}
		count -= Solace::narrow_cast<styxe::size_type>(sent);
	}

	return Solace::Ok();
}
```

[`MSG_MORE`](https://man7.org/linux/man-pages/man2/send.2.html) hints that data
follows the prefix. [`sendfile()`](https://man7.org/linux/man-pages/man2/sendfile.2.html)
advances the local offset while leaving the file descriptor's shared position
alone. Both calls can make partial progress. For a nonblocking socket, retain
the prefix, cursor, current file offset and remaining count across `EAGAIN`.
Resume on writability. Never interleave another tag, restart the prefix or
insert an `Rerror` halfway through a frame.

Keep the file bytes unchanged while the transport can still reference them.
An open descriptor does not prevent concurrent overwrites or truncation. Use
an immutable version or snapshot when necessary. For a device or mutable file
whose result size is unknown, read into stable storage first and encode the
actual count. Memory-backed callers can use `writev()` to send the prefix and
data together, advancing across both buffers on short writes.

## Encrypted TCP with kTLS

The same prefix works after a TLS handshake on a connection with Linux
[kTLS transmit support](https://docs.kernel.org/networking/tls.html) enabled.
Both the prefix and file data must traverse the same TLS session. Use the
example above only if the application manages kTLS directly. For a TLS library
that owns the connection, use its write and file-send APIs and check that
transmit offload is active. Fall back to buffered TLS writes if needed.
Never send plaintext directly to a socket managed by userspace TLS.

Kernel TLS can encrypt in software. Direct file-page transmission with
`TLS_TX_ZEROCOPY_RO` requires compatible device offload and read-only data.
Measure CPU cost and throughput on the target system. The prefix encoder
itself makes no guarantee about copies inside the network stack.

## Client example with a detached write

```cpp
auto const maybePrefix = styxe::encodeWriteRequestPrefix(
	42, styxe::Request::Partial::Write{7, 4096}, 2048, 8192);
```

Check `maybePrefix.isOk()` before using `maybePrefix.unwrap().data()`. Send
those 23 bytes followed by 2048 bytes from the client. The frame size is 2071.
The offset 4096 applies to fid 7 on the server. The client chooses its source
offset separately. Check the returned `Rwrite` count for a short write.
