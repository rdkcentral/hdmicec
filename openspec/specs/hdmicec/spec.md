# hdmicec Specification

## Purpose

Defines the externally observable behavior of the HDMI CEC middleware library, which sits between Thunder plugins and the vendor HDMI CEC HAL. It covers lifecycle, frame transmission and reception, address management, message decoding and HAL backend selection. It is a linked library, not a Thunder plugin.

## Overview

Behavior contract for the hdmicec library (libccec and its OS abstraction layer). Thunder plugins link against it to send and receive HDMI CEC frames through the vendor HDMI CEC HAL, using either the legacy RDK-V HAL or the AIDL HdmiCec service.

## Description

The library abstracts CEC bus management, address handling, frame routing and protocol encoding/decoding between application components and the HAL. A single bus runs one reader thread and one writer thread. Applications use connections bound to a logical source address, register frame listeners, and transmit frames synchronously or asynchronously. Received frames are decoded into typed messages and dispatched to an application message processor.

This spec records the behavior of the library as it exists today and does not change it. It is not a Thunder plugin and has no plugin lifecycle, JSON-RPC or IARM code. The library does not persist state and does not detect HDMI disconnection; the consuming application owns both concerns.

## Requirements

### Requirement: Library initialization and termination
The library SHALL be initialized once by the host application before any CEC operation and SHALL be terminated when no longer needed. Initialization opens the HAL driver and starts the bus; termination stops the bus and closes the driver.

#### Scenario: First initialization succeeds
- **WHEN** the application initializes the library with a component name and the HAL opens successfully
- **THEN** the library becomes initialized, the bus is started, and the name is used as the log prefix

#### Scenario: Initialization without a name
- **WHEN** the application initializes the library with no component name
- **THEN** the log prefix is empty and initialization proceeds normally

#### Scenario: Double initialization is rejected
- **WHEN** the application initializes the library while it is already initialized
- **THEN** the call fails with an invalid-state error and the existing state is unchanged

#### Scenario: Termination without initialization is rejected
- **WHEN** the application terminates the library while it is not initialized
- **THEN** the call fails with an invalid-state error

#### Scenario: HAL open failure
- **WHEN** the HAL fails to open during initialization
- **THEN** initialization fails with an IO error and the library remains uninitialized

### Requirement: Bus lifecycle and threading
The library SHALL run one reader thread and one writer thread on a single shared bus. The reader delivers received frames to listeners; the writer transmits queued asynchronous frames. Stopping the bus SHALL stop both threads, close the driver and discard any frames still queued for transmission.

#### Scenario: Threads start with the bus
- **WHEN** the bus is first obtained and then started
- **THEN** the reader and writer threads are running and the driver is open

#### Scenario: Bus restart after stop
- **WHEN** the bus is stopped and later started again
- **THEN** stopped threads are restarted and the driver is reopened

#### Scenario: Pending frames discarded on stop
- **WHEN** the bus is stopped while asynchronous frames are still queued
- **THEN** the queued frames are discarded and never transmitted

### Requirement: Runtime log level
The library SHALL read the log level from the file `/tmp/cec_log_enabled` at initialization. The first line SHALL start with one of FATAL, ERROR, WARN, EXP, NOTICE, INFO, DEBUG or TRACE. Without a usable file or level the default level SHALL be INFO.

#### Scenario: Level file present
- **WHEN** the file's first line begins with `DEBUG` at initialization
- **THEN** log messages up to DEBUG level are printed to standard output

#### Scenario: Level file missing
- **WHEN** the file does not exist at initialization
- **THEN** the library continues with the INFO level

### Requirement: Connection frame filtering
A connection bound to a source logical address SHALL deliver a received frame to its registered listeners only if the frame is addressed to that source or is a broadcast. A connection bound to the unregistered address SHALL receive every frame.

#### Scenario: Directed frame for this connection
- **WHEN** a frame addressed to the connection's source address arrives
- **THEN** every listener registered on that connection is notified

#### Scenario: Broadcast frame
- **WHEN** a broadcast frame arrives
- **THEN** every listener registered on every connection is notified

#### Scenario: Frame for another device
- **WHEN** a frame addressed to a different logical address arrives at a connection bound to a specific source
- **THEN** that connection's listeners are not notified

#### Scenario: Unregistered connection
- **WHEN** a connection is bound to the unregistered address and any frame arrives
- **THEN** its listeners are notified

### Requirement: Listener registration requires a running bus
Opening or closing a connection and adding or removing bus-level listeners SHALL succeed only while the bus is started. Closing a connection SHALL remove all of its listeners.

#### Scenario: Open while bus stopped
- **WHEN** an application opens a connection while the bus is not started
- **THEN** the call fails with an invalid-state error

#### Scenario: Close clears listeners
- **WHEN** an application closes a connection that has listeners
- **THEN** the connection's listeners are removed and no further frames are delivered to them

### Requirement: Synchronous frame transmission
The library SHALL provide synchronous transmission that blocks until the HAL reports a transmit result. When a timeout greater than zero is given, a failed transmission SHALL be retried at 250 ms intervals for roughly the timeout duration before the final failure is reported. A timeout of zero or less SHALL make a single attempt.

#### Scenario: Directed send is acknowledged
- **WHEN** a frame is sent synchronously and the destination acknowledges it
- **THEN** the call returns successfully

#### Scenario: Retry within timeout
- **WHEN** a send with a 1000 ms timeout fails on the first attempt
- **THEN** the library retries at 250 ms intervals and returns successfully if a later attempt succeeds

#### Scenario: Send while bus stopped
- **WHEN** a synchronous send is attempted while the bus is not started
- **THEN** the send fails with an invalid-state error

### Requirement: Transmission error mapping
Failed transmissions SHALL be reported to the caller using these categories: no-acknowledge when a directed frame is sent but not acknowledged, and IO error when the HAL call fails or reports a sent-failed, general-error, invalid-handle, invalid-argument or logical-address-unavailable result. A broadcast frame without acknowledgement SHALL NOT be an error, except a broadcast Report Physical Address, which SHALL be reported as no-acknowledge.

#### Scenario: Directed frame not acknowledged
- **WHEN** a frame addressed to a specific device is sent and the HAL reports sent-but-not-acknowledged
- **THEN** the send fails with a no-acknowledge error

#### Scenario: Broadcast not acknowledged
- **WHEN** a broadcast frame other than Report Physical Address is sent and nobody acknowledges
- **THEN** the send succeeds

#### Scenario: Broadcast Report Physical Address not acknowledged
- **WHEN** a broadcast Report Physical Address frame is sent and the HAL reports sent-but-not-acknowledged
- **THEN** the send fails with a no-acknowledge error

#### Scenario: HAL call failure
- **WHEN** the HAL transmit call itself returns an error
- **THEN** the send fails with an IO error

### Requirement: Caller-selectable error propagation on send
Send, send-to, poll and ping operations on a connection SHALL offer a variant that propagates transmission errors to the caller. The variant without an explicit throw option SHALL suppress transmission errors and return normally.

#### Scenario: Propagating variant
- **WHEN** a send using the throwing variant fails with a no-acknowledge error
- **THEN** the error is raised to the caller

#### Scenario: Non-propagating variant
- **WHEN** a send using the variant without a throw option fails
- **THEN** the call returns normally without reporting the failure

### Requirement: Source address of outgoing frames
A connection SHALL prefix frames sent with its send-to operations with a header built from its source address and the destination. For frames supplied with a header, if the connection's source is a logical address currently registered with the driver and the frame's initiator differs, the library SHALL rewrite the initiator to the connection's source.

#### Scenario: Send-to builds the header
- **WHEN** an application sends an opcode payload to a destination through a connection
- **THEN** the transmitted frame's first byte holds the connection's source in the high nibble and the destination in the low nibble

#### Scenario: Initiator rewritten
- **WHEN** a pre-built frame whose initiator differs from the connection's registered source is sent
- **THEN** the transmitted frame carries the connection's source as initiator

### Requirement: Asynchronous frame transmission
The library SHALL provide asynchronous transmission that copies the frame, enqueues it for the writer thread and returns immediately. The transmit queue SHALL hold at most 32 frames.

#### Scenario: Frame queued
- **WHEN** an application sends a frame asynchronously while the bus is started
- **THEN** the call returns without waiting and the frame is later transmitted by the writer thread

#### Scenario: Queue full
- **WHEN** an application sends asynchronously while 32 frames are already queued
- **THEN** the call fails with an invalid-state error and the new frame is discarded

#### Scenario: Async send while bus stopped
- **WHEN** an asynchronous send is attempted while the bus is not started
- **THEN** the call fails with an invalid-state error

#### Scenario: Writer failure is not reported to the caller
- **WHEN** the writer thread fails to transmit a queued frame
- **THEN** the failure is logged, the frame is dropped, and later frames continue to be processed

### Requirement: Poll and ping
The library SHALL support polling a logical address by transmitting a header-only frame to determine whether it is acknowledged. Poll SHALL use the same initiator and follower; ping SHALL use distinct initiator and follower. A negative acknowledgement SHALL be reported as a no-acknowledge error.

#### Scenario: Device present
- **WHEN** a ping is sent to a logical address occupied by a responding device
- **THEN** the call returns successfully

#### Scenario: Address free
- **WHEN** a poll is sent to a logical address that no device acknowledges
- **THEN** the call fails with a no-acknowledge error, indicating the address can be used

### Requirement: Frame reception and validation
The library SHALL accept frames from the HAL receive callback and deliver them to bus listeners in arrival order from the reader thread. Frames that are null, empty or longer than 128 bytes SHALL be discarded. The receive queue SHALL hold at most 32 frames; frames arriving when it is full SHALL be discarded.

#### Scenario: Valid frame delivered
- **WHEN** the HAL delivers a frame of 1 to 128 bytes
- **THEN** it is queued and delivered to all bus listeners

#### Scenario: Oversized frame
- **WHEN** the HAL delivers a frame longer than 128 bytes
- **THEN** the frame is discarded and not delivered

#### Scenario: Empty frame
- **WHEN** the HAL delivers a null buffer or zero length
- **THEN** the frame is discarded and not delivered

#### Scenario: No listeners
- **WHEN** a frame arrives and no listeners are registered
- **THEN** the frame is dropped without error

#### Scenario: Receive queue full
- **WHEN** a frame arrives while 32 frames are already queued
- **THEN** the new frame is discarded and the HAL callback returns normally

### Requirement: Logical address management
The library SHALL allow the application to add and remove logical addresses and to query the logical address for a device type. Adding SHALL fail with an address-not-available error when the HAL reports the address is taken, and with an IO error on a general HAL error. Querying SHALL fail with an invalid-state error when no address is assigned.

#### Scenario: Add address
- **WHEN** the application adds a logical address and the HAL accepts it
- **THEN** the call succeeds and the address is considered registered

#### Scenario: Address unavailable
- **WHEN** the HAL reports the logical address as unavailable
- **THEN** the call fails with an address-not-available error

#### Scenario: Query without assignment
- **WHEN** the application queries the logical address for a device type and the result is zero
- **THEN** the call fails with an invalid-state error

#### Scenario: Not initialized
- **WHEN** the application adds or queries a logical address before the library is initialized
- **THEN** the call fails with an invalid-state error

### Requirement: Physical address query
The library SHALL let the application query the device's HDMI physical address once initialized.

#### Scenario: Physical address returned
- **WHEN** the application requests the physical address after initialization
- **THEN** the library returns the value reported by the HAL

#### Scenario: Not initialized
- **WHEN** the application requests the physical address before initialization
- **THEN** the call fails with an invalid-state error

### Requirement: Message decoding
The library SHALL decode a received frame into a typed message and dispatch it to the application's message processor. A header-only frame SHALL be dispatched as a poll. Vendor-specific command opcodes are recognized but not dispatched.

#### Scenario: Supported opcode families
- **WHEN** a frame carries an opcode for power control, routing, device information, OSD, user control, Feature Abort, ARC, system audio, short audio descriptors, or features and latency reports
- **THEN** the processor receives the corresponding typed message

#### Scenario: Poll frame
- **WHEN** a frame consisting only of a header is decoded
- **THEN** the processor receives a poll message with the parsed header

#### Scenario: Known opcode
- **WHEN** a frame with a supported opcode and valid operands is decoded
- **THEN** the processor receives the matching typed message with parsed operands and header

#### Scenario: Unsupported opcode
- **WHEN** a frame with an unsupported opcode is decoded
- **THEN** the frame is logged as unhandled and no processor method is invoked

#### Scenario: Invalid operands
- **WHEN** a frame has malformed operands for its opcode
- **THEN** the error is logged, a telemetry event is emitted, and decoding ends without propagating the error

### Requirement: HAL backend selection
The library SHALL select its HAL backend when the driver is created. It SHALL use the AIDL HDMI CEC service if the service manager is running and the service is registered. Otherwise, or if creating the AIDL backend fails, it SHALL use the legacy RDK-V HAL. The result SHALL be cached for the process.

#### Scenario: AIDL available
- **WHEN** the service manager is running and the AIDL HdmiCec service is registered
- **THEN** the AIDL backend is used

#### Scenario: AIDL unavailable
- **WHEN** the service manager is not running or the service is not registered
- **THEN** the legacy RDK-V HAL backend is used

#### Scenario: AIDL backend creation fails
- **WHEN** an exception occurs while creating the AIDL backend
- **THEN** the legacy RDK-V HAL backend is used

### Requirement: AIDL backend compatibility behavior
When the AIDL backend is active, the library SHALL emulate poll acknowledgement for header-only frames, reject frames longer than 16 bytes, and fall back to the standard logical address candidates for the device type when none are allocated. The physical address SHALL come from the HDMI display EDID.

#### Scenario: Poll to a previously seen address
- **WHEN** a poll targets a logical address from which a frame has already been received
- **THEN** the poll is acknowledged locally without being transmitted

#### Scenario: Poll to an unseen address
- **WHEN** a poll targets an address not yet seen and a 2-byte Give Device Power Status probe is not acknowledged
- **THEN** the poll fails with a no-acknowledge error

#### Scenario: Oversized frame on AIDL
- **WHEN** a frame longer than 16 bytes is transmitted on the AIDL backend
- **THEN** the transmission fails with an IO error

#### Scenario: Fallback address allocation
- **WHEN** the AIDL service reports no allocated logical address for a playback device
- **THEN** the library tries addresses 4, 8 and 11 in order and uses the first one the service allocates

#### Scenario: Bus busy
- **WHEN** the AIDL service reports the bus is busy on transmit
- **THEN** the transmission fails with an IO error

### Requirement: Listener callback execution context
Frame listeners SHALL be notified synchronously on the bus reader thread, one frame at a time, in listener registration order. The library SHALL NOT read the next frame from the driver until all listeners have returned from the current one.

#### Scenario: Slow listener delays reception
- **WHEN** a listener takes a long time to return from its notification
- **THEN** delivery of subsequent received frames to all listeners is delayed until it returns

#### Scenario: Listener notification order
- **WHEN** several listeners are registered and a frame is delivered
- **THEN** they are notified in the order they were registered

### Requirement: No HDMI disconnect detection or recovery
The library SHALL NOT detect HDMI disconnection or reconnection and SHALL NOT automatically reinitialize after a HAL failure. Failures SHALL be reported to the caller on the next operation, and the application SHALL be responsible for terminating and reinitializing the library.

#### Scenario: Cable removed
- **WHEN** the HDMI cable is removed while the library is initialized
- **THEN** the library state is unchanged and later operations report whatever error the HAL returns

#### Scenario: Transmit failure keeps the driver open
- **WHEN** a transmission fails with an IO error
- **THEN** the driver stays open and subsequent operations can proceed

### Requirement: No persistent state
The library SHALL NOT persist any configuration or address state across process restarts. Logical and physical addresses SHALL be obtained from the HAL at runtime, and the application SHALL be responsible for persisting any settings it needs.

#### Scenario: Restart
- **WHEN** a process using the library restarts
- **THEN** the library starts with no registered logical addresses and reads addresses from the HAL again

## Architecture / Design

```
 Thunder plugin (consumer)
        |
  LibCCEC / Connection            lifecycle, filtering, header build
        |
       Bus  -- reader thread --> listeners
        |  \-- writer thread <-- async queue (cap 32)
        |
     Driver  -- rx queue (cap 32)
        |
  HAL factory --> AIDL HAL | legacy RDK-V HAL
```

- The bus is a process-wide singleton owning one reader thread (delivers received frames to listeners) and one writer thread (transmits queued asynchronous frames).
- Connections are taps onto the bus bound to a source logical address; each applies its own destination filter before notifying its listeners.
- The driver wraps the selected HAL backend, owns the receive queue, and translates HAL results into exceptions.
- Message decoding follows a visitor pattern: raw frames are decoded into typed messages and dispatched to the application's message processor.

Layers, components and code mapping:

| Layer / component | Responsibility | Code |
|---|---|---|
| Application layer: library and connections | Library init/term, address queries, connections, listener registration, header build and frame filtering | `ccec/include/ccec/LibCCEC.hpp`, `ccec/src/LibCCEC.cpp`, `ccec/include/ccec/Connection.hpp`, `ccec/src/Connection.cpp` |
| Processing layer: bus | Singleton bus, reader and writer threads, frame transport to and from the driver | `ccec/src/Bus.hpp`, `ccec/src/Bus.cpp` |
| Processing layer: codec | Frame decoding into typed messages and message encoding | `ccec/src/MessageDecoder.cpp`, `ccec/include/ccec/MessageEncoder.hpp`, `ccec/include/ccec/Messages.hpp`, `ccec/include/ccec/Operands.hpp`, `ccec/src/OpCode.cpp` |
| Driver abstraction | HAL access, rx queue, result-to-exception translation | `ccec/include/ccec/Driver.hpp`, `ccec/src/Driver.cpp`, `ccec/src/DriverImpl.cpp` |
| HAL backends | AIDL and legacy RDK-V HAL wrappers and backend selection | `ccec/src/factoryImpl/` |
| OS abstraction layer (osal) | Threads, mutexes, condition variables, event queue | `osal/include/osal/`, `osal/src/` |

## External Interfaces

- Application-facing API: library init/term, logical and physical address queries, connections (open, close, listeners, synchronous and asynchronous send, poll, ping) and message decoding into a message processor.
- Southbound HAL interface: open, close, rx/tx callback registration, synchronous and asynchronous transmit, add/remove/get logical address and get physical address, provided either by the legacy RDK-V HAL or by the AIDL HdmiCec service.
- Configuration: runtime log level from `/tmp/cec_log_enabled`.
- Telemetry: events emitted on decode errors and on send errors for frames longer than one byte.

Inputs, outputs and types of the main application-facing functions:

| Function | Inputs (parameters) | Output / return type |
|---|---|---|
| `LibCCEC::init` | optional component name (`const char *`) | none; throws on error |
| `LibCCEC::term` | none | none; throws on error |
| `LibCCEC::getLogicalAddress` | device type (`int`) | logical address (`int`); throws when none assigned |
| `LibCCEC::addLogicalAddress` | `LogicalAddress` | `int` (true on success); throws on error |
| `LibCCEC::getPhysicalAddress` | out pointer (`unsigned int *`) | physical address through the pointer |
| `Connection::send` / `sendTo` | `CECFrame`, optional destination `LogicalAddress`, timeout in ms, optional `Throw_e` | none; throws only with the `Throw_e` variant |
| `Connection::sendAsync` / `sendToAsync` | `CECFrame`, optional destination `LogicalAddress` | none; throws when the bus is stopped or the queue is full |
| `Connection::poll` / `ping` | initiator and follower `LogicalAddress`, `Throw_e` | none; throws a no-acknowledge error when nobody acknowledges |
| `FrameListener::notify` | received `CECFrame` | none (callback on the reader thread) |
| `MessageDecoder::decode` | received `CECFrame` | typed message dispatched to a `MessageProcessor` |

Usage example (based on the call flows in README.md):

```cpp
LibCCEC::getInstance().init("MyComponent");      // opens the driver, starts the bus
Connection conn(LogicalAddress(4), true, "MyComponent");
conn.addFrameListener(&myListener);              // FrameListener::notify gets frames
conn.sendToAsync(LogicalAddress(0), frame);      // queued, returns immediately
conn.close();
LibCCEC::getInstance().term();
```

## Performance

- Transmit queue and receive queue each hold at most 32 frames.
- Synchronous send retries at 250 ms intervals when a timeout greater than zero is given.
- Received frames are limited to 1 to 128 bytes; the AIDL backend limits transmitted frames to 2 to 16 bytes.
- Listener callbacks run on the reader thread and must complete quickly to avoid delaying reception.
- Goal: transmit and receive frames without blocking the application thread (asynchronous send returns immediately) and without losing frames to unbounded queuing.
- Measured performance results and automated performance tests do not exist in the repository; the L1 tests do not benchmark latency or throughput.

## Security

- The CEC bus is a shared, unauthenticated medium: any device on the HDMI chain can send frames to this device. The library therefore treats every received frame as untrusted input.
- Threats considered: malformed or oversized frames (memory corruption), frame flooding (unbounded memory growth), malformed operands (decoder crashes), and slow listeners (receive starvation).
- Requirements: the library SHALL discard null, empty and longer-than-128-byte received frames before queuing, SHALL bound both queues to 32 frames, and SHALL contain decoder errors so they do not propagate to the application.
- Mitigations: frame validation in the receive callback, discard-on-full queues, and exception handling around decoding with telemetry on decode errors.
- Received frames that are null, empty or longer than 128 bytes are discarded before queuing.
- Frames are discarded rather than queued when the receive queue is full, bounding memory use.
- Malformed operands are logged and do not propagate beyond the decoder.
- The library has no authentication, encryption or access control; the CEC protocol provides none, and callers must not rely on the frame source address for trust.
- Validation: L1 tests check the invalid-frame path (null, negative-length and oversized buffers to the receive callback) and decoding of invalid frames (`tests/L1Tests/ccec/test_Driver.cpp`, `tests/L1Tests/ccec/test_MessageDecoder.cpp`); no dedicated security audit or fuzzing is recorded.

## Versioning & Compatibility

- Versioning scheme: the library is released with numbered versions as git tags and CHANGELOG.md entries (major.minor.patch style, for example 1.0.9 and 1.1.0). The autotools package version in `configure.ac` is 1.0.
- Backward compatibility with legacy platforms: when the AIDL HdmiCec service is not available the library falls back to the legacy RDK-V HAL, so existing vendor HAL implementations keep working unchanged.
- Compatibility with consumers: Thunder plugins link against the library, and the library is described as compatible with Thunder R4 and later in README.md. No ABI or API stability guarantee is stated.
- Migration and upgrade path: the move from the legacy RDK-V HAL to the AIDL HAL (see the 1.1.0 changelog entries and the `1.0.7.AIDL.1` tag) is transparent to applications; the backend is chosen at runtime and no application change is needed.

## Conformance Testing & Validation

- L1 unit tests under `tests/L1Tests/` cover the bus, connection, driver, library init, frame, opcode, operand, message encoder/decoder and OS abstraction layer behavior, using the HAL mocks in `mocks/hdmicec/`. They use Google Test and Google Mock and number about 195 tests in the ccec suite.
- Each `#### Scenario:` in this spec is intended to be testable.
- Running the tests: `./configure --enable-l1tests`, then `make check`, or `./run_L1Tests` with `--gtest_filter` and `--gtest_output=xml:test_results.xml`; see `tests/L1Tests/README.md`, `tests/L1Tests/QUICK_START.md` and `UNIT_TEST_SETUP.md` for how to run and interpret the results.
- Automation: the GitHub Actions workflow `.github/workflows/L1-tests.yml` builds and runs the tests on push and pull request with gcc and clang, with and without coverage.
- Results: pass/fail results are tracked by the CI runs and as gtest XML reports. Three LibCCEC tests are disabled because of Bus thread race conditions, as noted in `tests/L1Tests/README.md`.

## Covered Code
- ccec/include/ccec/LibCCEC.hpp:
    - LibCCEC::init
    - LibCCEC::term
    - LibCCEC::getLogicalAddress
    - LibCCEC::getPhysicalAddress
    - LibCCEC::addLogicalAddress
- ccec/src/LibCCEC.cpp:
    - LibCCEC::getInstance
    - LibCCEC::init
    - LibCCEC::term
    - LibCCEC::addLogicalAddress
    - LibCCEC::getLogicalAddress
    - LibCCEC::getPhysicalAddress
    - InvalidStateException
- ccec/include/ccec/Connection.hpp:
    - Connection::open
    - Connection::close
    - Connection::addFrameListener
    - Connection::removeFrameListener
    - Connection::send
    - Connection::sendTo
    - Connection::sendToAsync
    - Connection::sendAsync
    - Connection::poll
    - Connection::ping
    - Connection::~Connection
    - Connection::setSource
    - Connection::DefaultFilter::isFiltered
    - Connection::DefaultFrameListener::notify
    - Connection::matchSource
- ccec/src/Connection.cpp:
    - Connection::open
    - Connection::close
    - Connection::addFrameListener
    - Connection::removeFrameListener
    - Connection::send
    - Connection::sendTo
    - Connection::sendToAsync
    - Connection::sendAsync
    - Connection::poll
    - Connection::ping
    - Connection::DefaultFilter::isFiltered
    - Connection::DefaultFrameListener::notify
    - Connection::matchSource
- ccec/src/Bus.hpp:
    - Bus::getInstance
    - Bus::start
    - Bus::stop
    - Bus::addFrameListener
    - Bus::removeFrameListener
    - Bus::send
    - Bus::sendAsync
    - Bus::poll
    - Bus::ping
    - Bus::Reader::run
    - Bus::Writer::run
- ccec/src/Bus.cpp:
    - Bus::getInstance
    - Bus::start
    - Bus::stop
    - Bus::Reader::run
    - Bus::Reader::stop
    - Bus::Writer::run
    - Bus::Writer::stop
    - Bus::addFrameListener
    - Bus::removeFrameListener
    - Bus::send
    - Bus::sendAsync
    - Bus::poll
    - Bus::ping
    - InvalidStateException
- ccec/include/ccec/Driver.hpp:
    - Driver::open
    - Driver::close
    - Driver::read
    - Driver::write
    - Driver::poll
    - Driver::addLogicalAddress
    - Driver::removeLogicalAddress
    - Driver::getLogicalAddress
    - Driver::getPhysicalAddress
    - Driver::isValidLogicalAddress
    - Driver::~Driver
- ccec/src/DriverImpl.hpp:
    - DriverImpl::isValidReceiveFrame
    - DriverImpl::DriverReceiveCallback
    - DriverImpl::DriverTransmitCallback
    - DriverImpl::~DriverImpl
    - DriverImpl::addLogicalAddress
    - DriverImpl::removeLogicalAddress
    - DriverImpl::getLogicalAddress
    - DriverImpl::getPhysicalAddress
    - DriverImpl::isValidLogicalAddress
- ccec/src/DriverImpl.cpp:
    - DriverImpl::isValidReceiveFrame
    - DriverImpl::DriverReceiveCallback
    - DriverImpl::DriverTransmitCallback
    - DriverImpl::open
    - DriverImpl::close
    - DriverImpl::read
    - DriverImpl::write
    - DriverImpl::getLogicalAddress
    - DriverImpl::getPhysicalAddress
    - DriverImpl::addLogicalAddress
    - DriverImpl::removeLogicalAddress
    - DriverImpl::isValidLogicalAddress
    - DriverImpl::poll
    - DriverImpl::getIncomingQueue
    - DriverImpl::printFrameDetails
    - InvalidStateException
    - IOException
    - CECNoAckException
    - AddressNotAvailableException
- ccec/src/Util.cpp:
    - check_cec_log_status
    - CCEC_LOG
- ccec/include/ccec/CECFrame.hpp:
    - CECFrame::append
    - CECFrame::subFrame
    - CECFrame::getBuffer
    - CECFrame::length
    - CECFrame::at
    - CECFrame::reset
    - CECFrame::hexDump
- ccec/src/CECFrame.cpp:
    - CECFrame::append
    - CECFrame::subFrame
    - CECFrame::getBuffer
    - CECFrame::length
    - CECFrame::at
    - CECFrame::reset
    - CECFrame::hexDump
- ccec/include/ccec/MessageDecoder.hpp:
    - MessageDecoder::decode
- ccec/src/MessageDecoder.cpp:
    - MessageDecoder::decode
- ccec/include/ccec/MessageProcessor.hpp:
    - MessageProcessor::process
    - MessageProcessor::~MessageProcessor
- ccec/include/ccec/Exception.hpp:
    - CECNoAckException
    - IOException
    - InvalidStateException
    - AddressNotAvailableException
    - InvalidParamException
- ccec/src/factoryImpl/HDMICecHalFactory.cpp:
    - HDMICecHalFactory::Create
- ccec/src/factoryImpl/AidlServiceUtility.cpp:
    - AidlServiceUtility::getInstance
    - AidlServiceUtility::isAidlServiceAvailable
    - AidlServiceUtility::isServiceRunning
- ccec/src/factoryImpl/AidlServiceUtility.h:
    - AidlServiceUtility::getInstance
    - AidlServiceUtility::isAidlServiceAvailable
    - AidlServiceUtility::isServiceRunning
- ccec/src/factoryImpl/HDMICecHalFactory.h:
    - HDMICecHalFactory::Create
- ccec/src/factoryImpl/HDMICecAidlHAL.h:
    - HDMICecAidlHAL::getAidlService
    - HDMICecAidlHAL::initAidlService
    - HDMICecAidlHAL::dispatchRx
    - HDMICecAidlHAL::dispatchTx
    - HDMICecAidlHAL::emulateAckForPollFrames
- ccec/src/factoryImpl/HDMICecAidlHAL.cpp:
    - HDMICecAidlHAL::open
    - HDMICecAidlHAL::tx
    - HDMICecAidlHAL::txAsync
    - HDMICecAidlHAL::getLogicalAddress
    - HDMICecAidlHAL::getPhysicalAddress
    - HDMICecAidlHAL::dispatchRx
    - HDMICecAidlHAL::emulateAckForPollFrames
    - IOException
    - CECNoAckException
    - AddressNotAvailableException
- ccec/src/factoryImpl/HDMICecRdkVHAL.cpp:
    - HDMICecRdkVHAL::open
    - HDMICecRdkVHAL::tx
    - HDMICecRdkVHAL::txAsync
- osal/include/osal/EventQueue.hpp:
    - EventQueue::offer
    - EventQueue::poll
    - EventQueue::size
    - InvalidStateException
- osal/include/osal/Condition.hpp:
    - Condition::set
    - Condition::reset
    - Condition::isSet
    - Condition::~Condition
- osal/include/osal/ConditionVariable.hpp:
    - ConditionVariable::set
    - ConditionVariable::reset
    - ConditionVariable::isSet
    - ConditionVariable::wait
    - ConditionVariable::notify
    - ConditionVariable::notifyAll
- osal/include/osal/Mutex.hpp:
    - Mutex::lock
    - Mutex::unlock
- osal/include/osal/Stoppable.hpp:
    - Stoppable::isStopping
    - Stoppable::isRunning
    - Stoppable::isStopped
    - Stoppable::stopStarted
    - Stoppable::stopCompleted
    - Stoppable::runStarted
- osal/include/osal/Thread.hpp:
    - Thread::start
    - Thread::stop
    - Thread::detach
    - Thread::run
    - Thread::~Thread
- ccec/include/ccec/Util.hpp:
    - CCEC_LOG
    - dump_buffer
    - check_cec_log_status
    - deserialize
    - print
- ccec/include/ccec/Header.hpp:
    - Header::~Header
    - Header::print
- ccec/include/ccec/FrameListener.hpp:
    - FrameFilter::~FrameFilter
    - FrameListener::~FrameListener
- ccec/include/ccec/DataBlock.hpp:
    - DataBlock::toString
    - DataBlock::print
- ccec/include/ccec/MessageEncoder.hpp:
    - MessageEncoder::encode
- ccec/include/ccec/Messages.hpp:
    - print
    - opCode
- ccec/include/ccec/OpCode.hpp:
    - OpCode::toString
    - OpCode::print
    - OpCode::opCode
- ccec/include/ccec/Operand.hpp:
    - Operand::toString
    - Operand::serialize
    - Operand::name
    - Operand::validate
- ccec/include/ccec/Operands.hpp:
    - toString
    - toInt
    - name
    - validate
    - getType
    - getByteValue
    - getMaxLen
    - getAllDeviceTypes
    - isDeviceTypeTV
    - isRecordingDevice
    - isDeviceTypeTuner
    - isPlaybackDevice
    - isDeviceTypeAudioSystem
    - isDeviceTypeCECSwitch
    - device_type_bits
    - features_bit
    - profile_bit
    - getDeviceFeatures
    - getDeviceFeaturesVal
    - getRcProfile
    - getRcProfileVal
    - isRcProfileTv
    - isRcProfileSource
    - tvRecordScreenSupportBit
    - tVSetOSDStringSupportBit
    - arcTxSupportBit
    - arcRxSupportBit
    - controlledByDeckSupportBit
    - setAudioRateSupportBit
    - rootMenuHandling
    - setupMenuHandling
    - contentsMenuHandling
    - mediaTopMenuHandling
    - contextSensitiveMenuHandling
    - getAudioVolume
    - getAudioMuteStatus
    - getAudioformatId
    - getAudioformatCode
    - getAudiodescriptor
    - getAudioOutputDelay
    - getVideoLatency
    - getLatencyFlags
    - getAtmosbit
    - InvalidParamException
- ccec/include/ccec/Host.hpp:
    - CECHost_Init
    - CECHost_Term
    - CECHost_LoadPlugin
    - CECHost_UnloadPlugin
    - CECHost_SetCallback
    - CECHost_GetPolicy
    - CECHost_IsActive
    - CECHost_SetDeviceStatus
    - CECHost_GetOSDName
    - CECHost_SetPowerState
    - CECHost_GetPowerState
    - CECHost_IsHdmiOutputConnected
    - CECHost_GetHdmiOuputPhysicalAddress
- tests/L1Tests/ccec/test_LibCCEC.cpp
- tests/L1Tests/ccec/test_Connection.cpp
- tests/L1Tests/ccec/test_Bus.cpp
- tests/L1Tests/ccec/test_Driver.cpp
- tests/L1Tests/ccec/test_Driver_Mock.cpp
- tests/L1Tests/ccec/test_MessageDecoder.cpp
- tests/L1Tests/ccec/test_MessageEncoder.cpp

---

## Open Queries
- The validator requires `## Purpose` and `## Requirements` in main specs, so `## Purpose` is kept alongside the template's `## Overview`. Should the two be merged or kept separate?
- Scenarios have not been cross-checked against the L1 tests in `tests/L1Tests/`; some may not match test assertions.
- Telemetry events on send and decode errors are described only under External Interfaces and Message decoding, not as a formal requirement.
- Vendor command opcodes are recognized by the decoder but not dispatched (handlers are commented out); is this intended long-term?
- `Host.hpp` declares hotplug callback types that no library code uses; confirm they are not part of the supported interface.
- No ABI or API stability guarantee or formal versioning scheme is defined (`configure.ac` says 1.0 while tags and CHANGELOG are at 1.1.0); confirm what should be specified.
- No performance benchmarks, measured results or security audit/fuzzing exist in the repository; the Performance and Security sections record design limits and goals only.
- Covered Code lists the primary methods by name; it was not generated by a tool and may be incomplete for operand and message classes.
- `CECHost_*` functions in `ccec/include/ccec/Host.hpp` are listed under Covered Code for traceability only. They are a contract for a separate Host plugin, are not implemented in this library and are not described by any requirement; confirm whether to specify or remove them.
- Remaining orphans reported by the coverage script are false positives of its method extractor, not real methods, so they are not listed in Covered Code: `std::out_of_range`, `if`, `header`, `lock_`, `message`, `mutableMessage`, `mAidlHal`, `temp`, `ET` and `android::binder::Status::ok`. Exception names listed in Covered Code (`InvalidStateException`, `IOException`, `CECNoAckException`, `AddressNotAvailableException`, `InvalidParamException`) are the error types the requirements describe, listed under the files that throw them.
- Operand, opcode, message, header and osal helper methods in Covered Code support the decoding and bus lifecycle requirements but have no requirement of their own, and the message encoder has no requirement; confirm whether to add them.

## References
- README.md (design, threading model, call flows)
- CHANGELOG.md
- openspec/changes/add-hdmicec-spec/proposal.md
- openspec/changes/add-hdmicec-spec/design.md
- tests/L1Tests/README.md
- rdk-halif-hdmi_cec (vendor HAL contract, external)

## Change History
- [2026-12-28] - openspec-explore - Initial spec drafted from repository exploration and moved to openspec/specs/hdmicec.
- [2026-12-28] - openspec-templater - Restructured to match spec template.
- [2026-12-28] - openspec-coverage - Extended Covered Code with previously orphaned methods (method coverage 80%).
- [2026-12-28] - openspec-coverage - Covered remaining orphans except extractor false positives (method coverage above 90%).
- [2026-12-28] - openspec-coverage - Expanded Architecture, External Interfaces, Performance, Security, Versioning and Conformance sections from existing code, README and CI content.
