# Broker v2 IOCP message-pipe transport experiment

Status: isolated test-only Windows experiment. No production transport, service, authenticated client context, or filesystem handler integration.

## Purpose

The earlier overlapped frame experiment used an overlapped server write/read path while the peer used synchronous helpers. This experiment verifies a narrower but important architectural step: both ends of a connected message-mode named pipe can issue overlapped I/O against one I/O completion port (IOCP), and the caller can retain operation ownership until the corresponding completion packet is dequeued.

## Prototype model

- The server pipe is created with `FILE_FLAG_OVERLAPPED`; the client handle is opened with the same flag.
- After connection, both handles are associated with one completion port using distinct completion keys (server=1, client=2).
- Each operation record owns its `OVERLAPPED` as its first member, plus the operation buffer, requested length, transferred length and terminal error.
- The test submits a server write and client read together, dequeues both completions in either order, validates their keys/operation identities/byte counts, then submits the client ACK write and server ACK read in the same way.
- A lower-level exchange first proves synthetic bidirectional marker messages. The RYA2 paths use the actual `raya_frame_encode/decode` codec and `raya_response_tx/rx` state machines for RESPONSE_HEADER, sequential DATA, END, and per-frame ACKs; a separate exchange covers REQUEST, terminal ERROR, and ERROR ACK encoding/decoding.
- The RYA2 path shares one monotonic request deadline across all completion waits, verifies payload bytes and sequence/state transitions, and covers zero-byte, chunk-plus-one, and maximum 256 KiB responses.
- A separate concurrency case creates four independent message-mode pipe pairs, associates all eight endpoint handles with one completion port, submits four server-write/client-read operations concurrently, then submits four client-ACK/server-read operations concurrently. It validates completion-key and operation identity mapping and payloads across the shared port.
- The test waits for all terminal packets before the stack operation records or buffers leave scope.

## Cancellation and shutdown rules exercised

1. A completion-port wait timeout is only a wait outcome; it is not an I/O completion.
2. On timeout, the test requests targeted cancellation with `CancelIoEx`.
3. The operation record and buffer remain alive until its terminal completion packet is removed from the IOCP queue.
4. A cancel-versus-arrival race accepts only one terminal result: completed payload or `ERROR_OPERATION_ABORTED`.
5. The completion port is closed only after the outstanding operation has been drained.
6. The delayed peer writer uses its own OVERLAPPED/event and also drains terminal completion before releasing that event.

## Local validation

Built with MSVC x64 using `/W4 /WX /std:c11`.

- `build-iocp-message-pipe-transport-tests.cmd`: 14 assertions.
- Covered full-duplex marker exchange; actual RYA2 RESPONSE_HEADER/DATA/END encoding, decoding, TX/RX state transitions and ACK validation; zero-byte, chunk-plus-one and 256 KiB responses; REQUEST payload round-trip; terminal ERROR decode and ACK; four independent clients sharing one completion port with concurrent response/ACK operations; IOCP wait timeout; targeted cancellation and terminal drain; cancel-versus-arrival race; peer writer termination; and completion-port shutdown after drain.
- The build links `read-frame.c` and `relative-path.c` for the real frame codec.
- 2026-12-08 focused recheck: the build command was attempted but stopped before compilation because `cl.exe` was unavailable in the current process (`Run from an x64 Native Tools Command Prompt`). No new execution or assertion count is claimed.
- Existing 2026-12-05 local notes record 30 consecutive executions passing (420 assertions, zero failures); the 30-run count was not independently reproduced during this review. The source currently contains 14 `CHECK` assertions.
- `git diff --check` passed.

## Explicit limitations

- REQUEST, terminal ERROR and ERROR ACK are now exercised through IOCP, but malformed REQUEST/ERROR payloads and adversarial sequence/ACK cases remain to be added.
- The four-client case validates concurrent operations across separate pipe pairs, but not a bounded production queue, multiple IOCP worker threads, fairness, throughput, or backpressure under sustained load.
- It does not implement a persistent IOCP worker pool, stop packets, operation registry, admission cap, or production shutdown coordinator.
- The cancellation race is a local stress sample, not exhaustive deterministic fault injection.
- It does not yet cover disconnect during each protocol phase, partial/message-buffer edge cases, ERROR_MORE_DATA handling, overlapped connect lifecycle, or worker shutdown while completions are queued.
- No authenticated peer identity, per-principal policy, root registry, filesystem operation, Node dispatcher, or production service integration exists here.

## Next engineering gates

1. Add malformed REQUEST/ERROR payloads, wrong sequence values, duplicate ACKs, and invalid terminal ACK cases.
2. Add overlapped connect, peer disconnect at every phase, message truncation/ERROR_MORE_DATA and malformed-frame cases.
3. Add a bounded operation registry and explicit admission/shutdown state machine; every accepted operation must have exactly one owner and one terminal completion.
4. Add multiple IOCP worker threads and completion reordering, then cancel selected operations across concurrent clients.
5. Add deterministic fault injection and repeatable stress under a fixed operation cap.
6. Compare the measured IOCP design with the existing per-operation reaper prototype before selecting a production architecture.

This experiment is evidence for IOCP feasibility only. It does not change Phase 1 acceptance or Production readiness.
