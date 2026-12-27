# OneKVM RTSP Extension

English | [简体中文](README.zh-CN.md)

Expose the hardware-encoded OneKVM video stream to standard RTSP clients from
an out-of-process protocol extension. The runtime consumes OneKVM's encoded
stream directly and supports both H.264 and H.265 modes.

> **Build note:** This repository contains extension sources only. Release
> packages are built by the OpenEmbedded recipes in `onekvm-distro`; this
> repository does not provide a standalone release build.

## Features

- H.264 and H.265 RTSP video
- Configurable listen address, TCP port, and RTSP path
- Optional username and password authentication
- Requested frame rate, quality budget, maximum bitrate, QP, and GOP
- Direct use of OneKVM's encoded video capability without a software
  decode/re-encode step

## Install and enable

The package name is `onekvm-extension-rtsp`. Install it through your OneKVM
distribution package or image, then manage it with the plugin manager:

```sh
onekvm-extension enable rtsp
onekvm-extension disable rtsp
```

An enabled extension uses systemd socket activation (`Accept=no`). Only the
listener remains while idle; the first TCP connection starts the protocol
process with systemd's listening socket. After all clients leave, the process
exits following 30 seconds of idle time and the next connection starts it
again. RTSP also waits for UDP media sessions to end or expire. Disabling the
extension closes the listener and terminates its clients; changes to the bind
address or port recreate the socket. Bind addresses must be numeric IPv4 or
IPv6 addresses. This requires an Extension Host with `socket_activation`
support; manual execution without an inherited socket retains the normal
resident-server behavior.

## Configure and connect

Open the **RTSP** extension settings and configure the server. By default it
listens only on `127.0.0.1`, port `8554`, with path `/onekvm`. After changing
the bind address to one reachable by your client, connect to:

```text
rtsp://<your-onekvm-host>:8554/onekvm
```

The default request is H.264 at 60 FPS. When the device shares its main
encoder, RTSP uses that encoder's active codec and frame rate. Select H.264
or H.265 and the frame rate limit in the device video settings to change
them for all clients sharing the stream. Reconnect after switching codecs.
A maximum bitrate of `0`, QP
values of `0`, and a GOP value of `0` leave those encoder choices automatic.
The quality budget scales the video resources available to this consumer from
0.1 to 1.0.

RTSP credentials are optional but strongly recommended when the service is
reachable beyond a trusted network. RTSP does not provide the same transport
security as HTTPS; use a private network or VPN for remote access.

## How it works

The C++20 runtime uses Live555 for RTSP transport and subscribes to OneKVM's
`video.encoded` capability. Extension lifecycle hooks start or stop the server
without adding protocol code to OneKVM Core.

Viewers share one encoded video subscription. Each client has its own RTP
stream and starts on a complete keyframe, including when another viewer is
already playing. All NAL units in a picture share an RTP timestamp.
Core paces the live video.
The two-picture queue finishes any picture already on the wire. After a queue
overrun, the server requests a keyframe and resumes from that point.

## Development

Build the runtime and optional protocol test with CMake:

```sh
cmake -S . -B build -DONEKVM_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Development requires Live555, json-c, OpenSSL, and pthread-compatible thread
support. Release dependencies and packaging are defined by `onekvm-distro`.

## License

This project is licensed under the GNU General Public License v3.0. See
[`LICENSE`](LICENSE).
