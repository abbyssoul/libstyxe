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

[libapsio](https://github.com/abbyssoul/libapsio) uses the prefix for large
reads. See [what we learned from that](#what-libapsio-does-and-why) before you
design a server around the example below.

## Server example with Linux TCP

Choose the actual reply count before committing the first byte. For a stable
regular file, bound it by the requested count, bytes available at the offset
and `msize - ReadResponsePrefix::capacity()`. Check the lower bound on `msize`
before subtracting and handle offsets at or past EOF as zero available bytes.
Respect the export's I/O limits. With `msize = 8192`, at most 8181 bytes fit.
At EOF send the 11-byte prefix alone.

This is the shortest way to use the prefix. If files can become shorter while
they are served, use [a pipe](#what-libapsio-does-and-why) instead.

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
whose result size is unknown, get the data first and encode the actual count.
The data can go to a buffer, or for a regular file to a pipe. Memory-backed
callers can use `writev()` to send the prefix and data together, advancing
across both buffers on short writes.

## Encrypted TCP with kTLS

The same prefix works after a TLS handshake on a connection with Linux
[kTLS transmit support](https://docs.kernel.org/networking/tls.html) enabled.
Both the prefix and file data must traverse the same TLS session. Use the
example above only if the application manages kTLS directly. For a TLS library
that owns the connection, use its write and file-send APIs and check that
transmit offload is active. Fall back to buffered TLS writes if needed.
Never send plaintext directly to a socket managed by userspace TLS.

With OpenSSL, set `SSL_OP_ENABLE_KTLS` before the handshake and check each
connection after it with `BIO_get_ktls_send()`. Several things silently leave
the encryption to OpenSSL:

- The kernel module `tls` is not loaded. A process without privileges can not
  load it.
- OpenSSL was built without kTLS, which is its default. Its `Configure` also
  drops `enable-ktls` without an error if the name of the target does not begin
  with `linux` or `BSD`. The targets that Conan makes do not.
- The kernel does not support the cipher or the TLS version that was negotiated.

Kernel TLS can encrypt in software. Direct file-page transmission with
`TLS_TX_ZEROCOPY_RO` requires compatible device offload and read-only data.
The prefix encoder itself makes no guarantee about copies inside the network
stack. Software kTLS was still worth it for us, see the [results](#results).

## What libapsio does, and why

libapsio is the 9P server of this family. Its large reads were built after the
first version of this document, and differ from the example above. Its
[design document](https://github.com/abbyssoul/libapsio/blob/master/docs/design.md#sending-files-without-copies)
has the details.

**It sends through a pipe, not with `sendfile()`.** An I/O thread moves pages of
the file into a pipe with [`splice()`](https://man7.org/linux/man-pages/man2/splice.2.html).
The network thread then sends the prefix with `MSG_MORE`, and splices the pipe
to the socket. This has two advantages:

- **The count is certain.** The prefix is encoded when the data is in the pipe.
  If the file became shorter, the reply is shorter too. With `sendfile()` the
  count is already sent by then, and the connection has to be closed.
- **The disk does not hold up the network thread.** `sendfile()` waits for the
  disk, also with a nonblocking socket.

A pipe does not make a snapshot. If somebody overwrites the file before the data
is sent, the client can get some of the new bytes.

If you build this yourself:

- **Decide by what is there, not by what is asked for.** Clients ask for 512 KiB
  of a file of 4 KiB. The first version used a pipe for that and was 30% slower.
  libapsio uses pipes if at least 128 KiB are there to be read, and copies
  otherwise, as handing over to another thread costs more than a small copy.
- **Expect a pipe to take less than you ask.** Read the rest into a buffer and
  send it after the pipe. The count in the prefix is the sum of both.
- **Limit the pipes.** Linux limits the memory for pipes of each user. libapsio
  shares at most 32 pipes of 1 MiB, and copies if none is free.
- **Never use a pipe again that still has data.** The next reply would begin with
  bytes of another file, maybe for another user. Close it.
- **`splice()` has no `MSG_NOSIGNAL`.** Block `SIGPIPE` in the thread around it.
- **Only splice to a socket if the kernel encrypts**, or nothing has to be
  encrypted. Otherwise the file is sent as plaintext.

### Results

One client, reading large files with TLS 1.3 over loopback on a laptop. "Before"
is a server that copies, with encryption by OpenSSL. "After" has pipes and
software kTLS.

| | Before | After |
| --- | --- | --- |
| Speed | 1380 MB/s | 1900 MB/s |
| Processor time of the server | 0.72 s/GB | 0.52 s/GB |

- Small reads did not change.
- A 1 Gb/s network is the limit with either server, so there only the processor
  time can improve.
- kTLS in the client did not make it faster.

The full tables are in the
[comparison with NFS](https://github.com/abbyssoul/apsiod/blob/main/docs/nfs-comparison.md#without-copies).

## Receiving a `Twrite`

The server copies the data of writes, by decision. We measured the processor time
to receive and store it, without the 9P part:

| Way to store the data | kTLS, s/GB | No encryption, s/GB |
| --- | --- | --- |
| Read into a buffer, then `pwrite()` | 0.45 | 0.234 |
| The same, with `TLS_RX_EXPECT_NO_PAD` | 0.415 | |
| `splice()` from the socket to the file | 0.58 | 0.199 |
| `O_DIRECT` | 0.46 | |
| `RWF_DONTCACHE` | 0.53 | |
| Mapped file | 0.66 | |

`splice()` still copies into the page cache, and gets one TLS record of at most
16 KiB at a time. So it only helps without encryption.

`TLS_RX_EXPECT_NO_PAD` lets the kernel decrypt TLS 1.3 straight into the buffer.
**Do not set it before Linux 7.2.** If a client pads its records, older kernels
put data in the wrong place of the buffer. Kernel commit `1c8629651cb5` corrects
that. libapsio checks the version of the kernel.

What made writes faster was not to copy less, but never to let the network or the
disk wait:

- **The client** has to send the next `Twrite` as soon as any earlier one is
  answered. Ours waited for the last of a group, and then had nothing on its way.
- **The server** has to start writing to the disk early. Otherwise the final
  `Tfsync` waits for all of it.

Together they brought one writer from 99 to 117 MB/s on an emulated 1 Gb/s
network, which can carry 117.5 MB/s. This was not repeated on a real network yet.

## Client example with a detached write

```cpp
auto const maybePrefix = styxe::encodeWriteRequestPrefix(
	42, styxe::Request::Partial::Write{7, 4096}, 2048, 8192);
```

Check `maybePrefix.isOk()` before using `maybePrefix.unwrap().data()`. Send
those 23 bytes followed by 2048 bytes from the client. The frame size is 2071.
The offset 4096 applies to fid 7 on the server. The client chooses its source
offset separately. Check the returned `Rwrite` count for a short write.

A detached prefix saves the client one copy of the data in memory. If TLS runs in
the process, that is encrypted into another buffer anyway. Keep several writes on
their way first, as [described above](#receiving-a-twrite).
