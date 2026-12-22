# Svc::ComFlowSplitter

## 1. Introduction

`Svc::ComFlowSplitter` is an active component that sends one framed outbound stream to one or more
communication adapters. Upstream it presents the transmit side of the Communication Adapter
Interface. So it takes the place of a single adapter at the end of a framing chain. A mode
selects which adapters receive the stream and the one adapter that paces it. The pacing adapter
receives each frame, and only its return and status go upstream. Each best-effort adapter that is
ready receives a copy of the frame; one that is not ready receives nothing. A ground
command changes the mode between frames.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| SVC-COMFLOWSPLITTER-001 | ComFlowSplitter shall take each output's role per mode and the initial mode at configuration. | Unit Test |
| SVC-COMFLOWSPLITTER-002 | ComFlowSplitter shall assert on a configured mode without exactly one PACING output. | Unit Test |
| SVC-COMFLOWSPLITTER-003 | ComFlowSplitter shall assert on an initial mode that is not a `ComFlowMode` constant. | Unit Test |
| SVC-COMFLOWSPLITTER-004 | ComFlowSplitter shall assert on a queue shorter than `ComFlowSplitter.MinQueueDepth`. | Unit Test |
| SVC-COMFLOWSPLITTER-005 | ComFlowSplitter's upstream ports shall have the names and types of `Svc.Com`'s transmit side. | Inspection |
| SVC-COMFLOWSPLITTER-006 | ComFlowSplitter shall send each frame to the PACING output when that output is ready. | Unit Test |
| SVC-COMFLOWSPLITTER-007 | ComFlowSplitter shall hold a frame while the PACING output is not ready. | Unit Test |
| SVC-COMFLOWSPLITTER-008 | ComFlowSplitter shall send a copy of each frame to each ready BEST_EFFORT output. | Unit Test |
| SVC-COMFLOWSPLITTER-009 | ComFlowSplitter shall send copies only when it sends their frame to the PACING output. | Unit Test |
| SVC-COMFLOWSPLITTER-010 | ComFlowSplitter shall send nothing to an OFF output or an output that is not ready. | Unit Test |
| SVC-COMFLOWSPLITTER-011 | ComFlowSplitter shall count, per output, each frame not sent to a BEST_EFFORT output. | Unit Test |
| SVC-COMFLOWSPLITTER-012 | ComFlowSplitter shall take each copy from `bufferAllocate` and deallocate it when returned. | Unit Test |
| SVC-COMFLOWSPLITTER-013 | ComFlowSplitter shall skip a copy whose buffer is invalid or smaller than the frame. | Unit Test |
| SVC-COMFLOWSPLITTER-014 | Each frame and copy sent shall have the bytes and context received on `dataIn`. | Unit Test |
| SVC-COMFLOWSPLITTER-015 | ComFlowSplitter shall return each frame upstream once, after the PACING output returns it. | Unit Test |
| SVC-COMFLOWSPLITTER-016 | ComFlowSplitter shall send the PACING output's status for a frame upstream after its return. | Unit Test |
| SVC-COMFLOWSPLITTER-017 | ComFlowSplitter shall send upstream no status from an output other than the PACING output. | Unit Test |
| SVC-COMFLOWSPLITTER-018 | While upstream awaits start-up or recovery, ComFlowSplitter shall send one SUCCESS once PACING is ready. | Unit Test |
| SVC-COMFLOWSPLITTER-019 | ComFlowSplitter shall move each connected output's state per Table 3, in every role. | Unit Test |
| SVC-COMFLOWSPLITTER-020 | ComFlowSplitter shall count a status that Table 3 does not allow, and change no state. | Unit Test |
| SVC-COMFLOWSPLITTER-021 | ComFlowSplitter shall assert on a return from an output that has nothing out. | Unit Test |
| SVC-COMFLOWSPLITTER-022 | ComFlowSplitter shall assert on a frame received while it holds or has out another. | Unit Test |
| SVC-COMFLOWSPLITTER-023 | ComFlowSplitter shall drop and count a status beyond `MaxQueuedStatuses` queued for its output. | Unit Test |
| SVC-COMFLOWSPLITTER-024 | ComFlowSplitter shall change the mode only to a mode commanded by `SET_MODE`. | Unit Test |
| SVC-COMFLOWSPLITTER-025 | With no frame out, ComFlowSplitter shall apply a commanded mode when it processes the command. | Unit Test |
| SVC-COMFLOWSPLITTER-026 | With a frame out, ComFlowSplitter shall apply a commanded mode when that frame completes. | Unit Test |
| SVC-COMFLOWSPLITTER-027 | A `SET_MODE` naming another mode while a mode is pending shall replace the pending mode. | Unit Test |
| SVC-COMFLOWSPLITTER-028 | ComFlowSplitter shall complete each `SET_MODE` with a defined mode `OK`, before the mode takes effect, unless its `setModeInternal` finds the queue full. | Unit Test |
| SVC-COMFLOWSPLITTER-029 | ComFlowSplitter shall complete a `SET_MODE` with an undefined mode `FORMAT_ERROR`, and keep the mode. | Unit Test |
| SVC-COMFLOWSPLITTER-030 | ComFlowSplitter shall emit each Table 2 event on its condition. | Unit Test |
| SVC-COMFLOWSPLITTER-031 | ComFlowSplitter shall count timeout ticks only per Table 5. | Unit Test |
| SVC-COMFLOWSPLITTER-032 | The status timeout shall be `STATUS_TIMEOUT_TICKS` (Table 6) ticks; 0 disables it. | Unit Test |
| SVC-COMFLOWSPLITTER-033 | On a status timeout, ComFlowSplitter shall send FAILURE upstream and apply the pending mode. | Unit Test |
| SVC-COMFLOWSPLITTER-034 | ComFlowSplitter shall never time out the return of a frame. | Unit Test |
| SVC-COMFLOWSPLITTER-035 | ComFlowSplitter shall invoke a connected `flushOut` once after `flushIn` calls from the PACING output. | Unit Test |
| SVC-COMFLOWSPLITTER-036 | ComFlowSplitter shall count each `flushIn` call from a non-PACING output, or with `flushOut` unconnected. | Unit Test |
| SVC-COMFLOWSPLITTER-037 | On each `schedIn` tick, ComFlowSplitter shall write each Table 1 channel whose value changed. | Unit Test |
| SVC-COMFLOWSPLITTER-038 | ComFlowSplitter shall answer each health ping when `pingOut` is connected. | Unit Test |
| SVC-COMFLOWSPLITTER-039 | ComFlowSplitter shall assert on an unconnected PACING output in any mode. | Unit Test |
| SVC-COMFLOWSPLITTER-040 | ComFlowSplitter shall treat an unconnected BEST_EFFORT output as never ready. | Unit Test |
| SVC-COMFLOWSPLITTER-041 | A `SET_MODE` naming the mode in effect shall cancel a pending mode. | Unit Test |
| SVC-COMFLOWSPLITTER-042 | Upstream returns and statuses shall not wait for any BEST_EFFORT output's return or status. | Unit Test |
| SVC-COMFLOWSPLITTER-043 | ComFlowSplitter shall operate each output through an unmodified Communication Adapter. | Integration Test |
| SVC-COMFLOWSPLITTER-044 | ComFlowSplitter shall take its number of outputs and mode names from the project configuration. | Inspection |
| SVC-COMFLOWSPLITTER-045 | The build shall fail when a per-output telemetry array exceeds `FW_TLM_BUFFER_MAX_SIZE`. | Inspection |
| SVC-COMFLOWSPLITTER-046 | With `bufferAllocate` unconnected, ComFlowSplitter shall send no copies, count each drop, and emit no event. | Unit Test |
| SVC-COMFLOWSPLITTER-047 | ComFlowSplitter shall assert at configuration on each Table 4 port that is unconnected. | Unit Test |
| SVC-COMFLOWSPLITTER-048 | A return or status during the send shall act as one after it. | Unit Test |
| SVC-COMFLOWSPLITTER-049 | ComFlowSplitter shall assert on any input before configuration, and on a second configuration. | Unit Test |
| SVC-COMFLOWSPLITTER-050 | ComFlowSplitter shall assert on an invalid frame buffer, or a frame while upstream awaits SUCCESS. | Unit Test |
| SVC-COMFLOWSPLITTER-051 | A new `STATUS_TIMEOUT_TICKS` value shall apply from the next tick; one already reached expires then. | Unit Test |
| SVC-COMFLOWSPLITTER-052 | ComFlowSplitter shall start each output `NOT_READY`. | Unit Test |
| SVC-COMFLOWSPLITTER-053 | ComFlowSplitter shall reset the timeout tick count when Table 5 stops holding. | Unit Test |
| SVC-COMFLOWSPLITTER-054 | ComFlowSplitter shall emit no `FrameDropped` for an unconnected BEST_EFFORT output. | Unit Test |
| SVC-COMFLOWSPLITTER-055 | ComFlowSplitter shall count a status from an unconnected output, and change no state. | Unit Test |
| SVC-COMFLOWSPLITTER-056 | ComFlowSplitter shall emit `ReturnOverdue` once for each frame not returned within a non-zero `STATUS_TIMEOUT_TICKS`. | Unit Test |
| SVC-COMFLOWSPLITTER-057 | On a full queue, ComFlowSplitter shall drop a tick, flush, status or `SET_MODE` without an assert, and complete that `SET_MODE` `EXECUTION_ERROR`. | Unit Test |
| SVC-COMFLOWSPLITTER-058 | ComFlowSplitter shall assert at configuration unless the `ComFlowMode` values are 0 to `NumModes` - 1. | Inspection |

Table 1: telemetry channels. Each is written on change.

| Channel | Type | Content |
|---|---|---|
| `Mode` | `ComFlowMode` | The mode in effect |
| `States` | `OutputStates` | The state of each output (Table 3) |
| `FramesSent` | `OutputCounts` | Frames and copies sent to each output |
| `FramesDropped` | `OutputCounts` | Frames not sent to each BEST_EFFORT output: not ready, no copy buffer, the output unconnected, or `bufferAllocate` unconnected |
| `FlushesIgnored` | `OutputCounts` | `flushIn` calls from each output not passed to `flushOut`: not the PACING output, or `flushOut` unconnected |
| `UnexpectedStatuses` | `OutputCounts` | Statuses from each output that Table 3 does not allow, or from an output whose `outDataOut` is unconnected |
| `StatusesDropped` | `U32` | Statuses dropped: beyond `MaxQueuedStatuses` queued for their output, or with the queue full |

Table 2: events.

| Event | Severity | Condition |
|---|---|---|
| `ModeCommanded` | `ACTIVITY_LO` | A `SET_MODE` with a defined mode is received |
| `ModeChangePending` | `ACTIVITY_LO` | A commanded mode waits for the frame out |
| `ModeChangeCanceled` | `ACTIVITY_LO` | A `SET_MODE` naming the mode in effect cancels a pending mode |
| `ModeChanged` | `ACTIVITY_HI` | A mode takes effect |
| `StatusTimeout` | `WARNING_HI` | The status timeout expires |
| `ReturnOverdue` | `WARNING_HI` | The PACING output has not returned the frame out within a non-zero `STATUS_TIMEOUT_TICKS`; once for each frame |
| `FrameDropped` | `WARNING_LO`, throttle 2 per 300 s | A connected BEST_EFFORT output gets no copy because it is not ready, with `bufferAllocate` connected |
| `CopyAllocationFailed` | `WARNING_LO`, throttle 5 per 60 s | A BEST_EFFORT output gets no copy because no buffer fits |
| `UnexpectedStatus` | `WARNING_LO`, throttle 5 per 60 s | A status that Table 3 does not allow, or from an unconnected output |

Table 3: output states.

| From | Input | To |
|---|---|---|
| (start) | `configure()` | `NOT_READY` |
| `NOT_READY` | SUCCESS | `READY` |
| `READY` | frame or copy sent | `BUSY` |
| `BUSY` | return, and SUCCESS (either order) | `READY` |
| `BUSY` | return, and FAILURE (either order) | `NOT_READY` |
| `BUSY` | status timeout | `TIMED_OUT` |
| `TIMED_OUT` | SUCCESS | `READY` |
| `TIMED_OUT` | FAILURE | `NOT_READY` |

Table 4: ports that `configure()` requires.

| Port | When required |
|---|---|
| `dataReturnOut`, `comStatusOut` | Always |
| `outDataOut[i]` | Output `i` is PACING in any mode (SVC-COMFLOWSPLITTER-039) |
| `bufferDeallocate` | `bufferAllocate` is connected |

Table 5: when the status timeout counts ticks. It counts only while all three hold.

| Condition |
|---|
| A pending mode has a PACING output other than the PACING output of the frame out |
| The PACING output of the frame out has returned the frame |
| Its status for the frame has not arrived |

`flushOut` and `pingOut` are optional (SVC-COMFLOWSPLITTER-035, SVC-COMFLOWSPLITTER-036, SVC-COMFLOWSPLITTER-038).

Table 6: parameters.

| Parameter | Type | Default | Meaning |
|---|---|---|---|
| `STATUS_TIMEOUT_TICKS` | `U32` | 0 | `schedIn` ticks to wait for the old PACING output's status, and for a return before `ReturnOverdue`; 0 waits for ever |

A value `n` waits more than `n` - 1 and at most `n` `schedIn` periods, because the first tick can
come at once. Use `n` of 2 or more for a wait of at least one period. With `n` = 1,
`ReturnOverdue` can report a return that is already queued.

> [!WARNING]
> With the default 0, a PACING adapter that returns at once and sends its status only when its
> link allows (for example a radio that waits for a data request) keeps a commanded mode pending
> for as long as the link is silent, and no output gets frames. Set a non-zero value for such
> adapters. When all downlink goes through this component, the parameter can otherwise only be
> set without seeing its command response.

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Communication Adapter Interface](../../../docs/reference/communication-adapter-interface.md) | F Prime `docs/reference/communication-adapter-interface.md` at `a297efff193` (v4.4.0-171) | Other | The status protocol on both sides of the component |

## 3. Design

### 3.1. Component Diagram

![Component Svc.ComFlowSplitter](img/ComFlowSplitter.svg)

Special ports: command, event, text event, telemetry, parameter and time.

### 3.2. Ports

Index `i` of `outDataOut`, `outDataReturnIn`, `outComStatusIn` and `flushIn` is output `i`: all four
connect to the same adapter.

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `async input` | `Svc.ComDataWithContext` | Frame to send, from the framer above | SVC-COMFLOWSPLITTER-005, SVC-COMFLOWSPLITTER-006, SVC-COMFLOWSPLITTER-007, SVC-COMFLOWSPLITTER-022, SVC-COMFLOWSPLITTER-050 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Returns the frame when the PACING output returns it | SVC-COMFLOWSPLITTER-005, SVC-COMFLOWSPLITTER-015, SVC-COMFLOWSPLITTER-042, SVC-COMFLOWSPLITTER-047 |
| `comStatusOut` | `output` | `Fw.SuccessCondition` | Status of the PACING output, and start-up or recovery SUCCESS | SVC-COMFLOWSPLITTER-005, SVC-COMFLOWSPLITTER-016, SVC-COMFLOWSPLITTER-017, SVC-COMFLOWSPLITTER-018, SVC-COMFLOWSPLITTER-033, SVC-COMFLOWSPLITTER-042, SVC-COMFLOWSPLITTER-047 |
| `outDataOut` | `output [NumOutputs]` | `Svc.ComDataWithContext` | Frame or copy to the adapter's `dataIn` | SVC-COMFLOWSPLITTER-006, SVC-COMFLOWSPLITTER-008, SVC-COMFLOWSPLITTER-009, SVC-COMFLOWSPLITTER-010, SVC-COMFLOWSPLITTER-014, SVC-COMFLOWSPLITTER-039, SVC-COMFLOWSPLITTER-040, SVC-COMFLOWSPLITTER-043, SVC-COMFLOWSPLITTER-048 |
| `outDataReturnIn` | `async input [NumOutputs]` | `Svc.ComDataWithContext` | The adapter's `dataReturnOut` | SVC-COMFLOWSPLITTER-012, SVC-COMFLOWSPLITTER-015, SVC-COMFLOWSPLITTER-021, SVC-COMFLOWSPLITTER-043, SVC-COMFLOWSPLITTER-048 |
| `outComStatusIn` | `sync input [NumOutputs]` | `Fw.SuccessCondition` | The adapter's `comStatusOut`; queues at most `MaxQueuedStatuses` for each output | SVC-COMFLOWSPLITTER-016, SVC-COMFLOWSPLITTER-017, SVC-COMFLOWSPLITTER-018, SVC-COMFLOWSPLITTER-019, SVC-COMFLOWSPLITTER-020, SVC-COMFLOWSPLITTER-023, SVC-COMFLOWSPLITTER-043, SVC-COMFLOWSPLITTER-048 |
| `flushIn` | `sync input [NumOutputs]` | `Svc.Sched` | Flush request from the output | SVC-COMFLOWSPLITTER-035, SVC-COMFLOWSPLITTER-036 |
| `flushOut` | `output` | `Svc.Sched` | Flush request upstream, for example to `ComAggregator.timeout` | SVC-COMFLOWSPLITTER-035 |
| `bufferAllocate` | `output` | `Fw.BufferGet` | Buffer for a copy; optional | SVC-COMFLOWSPLITTER-012, SVC-COMFLOWSPLITTER-013, SVC-COMFLOWSPLITTER-046 |
| `bufferDeallocate` | `output` | `Fw.BufferSend` | Copy that an output returned | SVC-COMFLOWSPLITTER-012, SVC-COMFLOWSPLITTER-047 |
| `schedIn` | `sync input` | `Svc.Sched` | Tick for the status timeout and telemetry | SVC-COMFLOWSPLITTER-031, SVC-COMFLOWSPLITTER-032, SVC-COMFLOWSPLITTER-037, SVC-COMFLOWSPLITTER-051 |
| `pingIn` | `async input`, `drop` | `Svc.Ping` | Health ping | SVC-COMFLOWSPLITTER-038 |
| `pingOut` | `output` | `Svc.Ping` | Health ping reply | SVC-COMFLOWSPLITTER-038 |
| `statusInternal` | `internal`, `hook` | `(outputNum: FwIndexType, status: Fw.Success)` | `outComStatusIn` work on the component thread | SVC-COMFLOWSPLITTER-019, SVC-COMFLOWSPLITTER-020, SVC-COMFLOWSPLITTER-023, SVC-COMFLOWSPLITTER-057 |
| `flushInternal` | `internal`, `hook` | `(outputNum: FwIndexType)` | `flushIn` work on the component thread | SVC-COMFLOWSPLITTER-035, SVC-COMFLOWSPLITTER-036, SVC-COMFLOWSPLITTER-057 |
| `schedInternal` | `internal`, `hook` | - | `schedIn` work on the component thread | SVC-COMFLOWSPLITTER-031, SVC-COMFLOWSPLITTER-032, SVC-COMFLOWSPLITTER-037, SVC-COMFLOWSPLITTER-056, SVC-COMFLOWSPLITTER-057 |
| `setModeInternal` | `internal`, `hook` | - | `SET_MODE` work on the component thread | SVC-COMFLOWSPLITTER-025, SVC-COMFLOWSPLITTER-026, SVC-COMFLOWSPLITTER-027, SVC-COMFLOWSPLITTER-041, SVC-COMFLOWSPLITTER-057 |

All state changes run on the component thread, so no lock is needed. A synchronous adapter
returns and sends its status inside `outDataOut`; both are queued, so no handler is re-entered.

The sync inputs bound what they queue, so an input that does not keep the protocol cannot take the
queue slots of the async inputs, which assert on a full queue:

- `flushIn`, `schedIn` and `SET_MODE` queue at most one internal message each, as
  `DpManager.schedIn` does;
- `outComStatusIn` queues at most `MaxQueuedStatuses` statuses for each output, and drops and
  counts the rest. An adapter that keeps the protocol never has more queued.

Each internal port has an overflow `hook`, as `DpManager.schedInInternal` has. On a full queue the
message is dropped: the status hook counts the status, and the other hooks clear their queued flag.
A `SET_MODE` whose `setModeInternal` finds the queue full completes `EXECUTION_ERROR`. With the queue at least `MinQueueDepth` this happens only
when `dataIn`, the returns or the pings break the protocol.

### 3.3. State

| Member | Values | Meaning |
|---|---|---|
| `m_table` | `ComFlowSplitter_ModeTable` | Role of each output in each mode, from `configure()` |
| `m_pacing[m]` | output index | The PACING output of mode `m`, from `m_table` |
| `m_mode` | `ComFlowSplitterCfg::ComFlowMode` | The mode in effect |
| `m_pendingMode`, `m_modePending` | mode, `bool` | A commanded mode that waits for the frame out to complete |
| `m_flow` | `IDLE`, `HOLDING`, `OUT` | No frame; a frame held and sent nowhere; a frame out |
| `m_frame`, `m_context` | `Fw::Buffer`, `ComCfg::FrameContext` | The frame held or out, as received on `dataIn` |
| `m_pacer` | output index | The PACING output of the frame out |
| `m_pacerReturned` | `bool` | The PACING output returned the frame out |
| `m_upstreamWaiting` | `bool` | Upstream waits for a start-up or recovery SUCCESS |
| `m_configured` | `bool` | `configure()` has run |
| `m_states[i]` | `ComFlowSplitter_OutputState` | `NOT_READY`, `READY`, `BUSY` or `TIMED_OUT`, for every output (Table 3) |
| `m_awaitReturn[i]`, `m_awaitStatus[i]` | `bool` | Output `i` still owes the return, or the status, of the frame or copy sent to it |
| `m_earlyStatus[i]` | `Fw::Success` | The status that output `i` sent before its return, held until the return |
| `m_copies[i]` | `Fw::Buffer` | The copy out to output `i`, if any |
| `m_framesSent[i]`, `m_framesDropped[i]`, `m_flushesIgnored[i]`, `m_unexpectedStatuses[i]` | `U32` | The counts of Table 1, for each output |
| `m_timeoutTicks` | `U32` | Ticks counted toward `STATUS_TIMEOUT_TICKS` |
| `m_returnTicks`, `m_returnOverdue` | `U32`, `bool` | Ticks the frame out has waited for its return, and whether `ReturnOverdue` was emitted for it |
| `m_requestedMode`, `m_setModeQueued` | atomic | The last `SET_MODE` mode, and whether `setModeInternal` is queued |
| `m_flushQueued[i]`, `m_schedQueued` | atomic `bool` | Whether `flushInternal(i)` or `schedInternal` is queued |
| `m_flushCalls[i]` | atomic `U32` | `flushIn` calls from output `i` not yet handled on the thread |
| `m_statusesQueued[i]` | atomic `U32` | Statuses from output `i` queued and not yet handled, at most `MaxQueuedStatuses` |
| `m_statusesDropped` | atomic `U32` | Statuses dropped: over `MaxQueuedStatuses`, or by the `statusInternal` hook |
| `m_setModeOverflow` | atomic `bool` | The `setModeInternal` invoke of the `SET_MODE` in progress found the queue full |

`m_flow` follows this diagram. A mode is applied only in `IDLE` or `HOLDING`.

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> OUT: dataIn, PACING output ready
    IDLE --> HOLDING: dataIn, PACING output not ready
    HOLDING --> OUT: the PACING output becomes ready, or a mode with a ready PACING output
    OUT --> IDLE: PACING output returned the frame and sent its status
    OUT --> IDLE: status timeout
```

Each output's state follows this diagram (Table 3), in every role. A status that it does not show
is unexpected: it is counted and reported, and it changes nothing. An unconnected output stays
`NOT_READY`.

```mermaid
stateDiagram-v2
    [*] --> NOT_READY
    NOT_READY --> READY: SUCCESS
    READY --> BUSY: frame or copy sent
    BUSY --> READY: returned, and SUCCESS
    BUSY --> NOT_READY: returned, and FAILURE
    BUSY --> TIMED_OUT: status timeout
    TIMED_OUT --> READY: SUCCESS
    TIMED_OUT --> NOT_READY: FAILURE
```

### 3.4. Configuration and Setup

`default/config/ComFlowSplitterCfg.fpp` holds what a project changes. A project overrides the whole
file.

```fpp
module Svc {
  module ComFlowSplitterCfg {
    constant NumOutputs = 4  @< Outputs of each instance
    constant NumModes = 4    @< Constants in ComFlowMode
    enum ComFlowMode: U8 { MODE_0, MODE_1, MODE_2, MODE_3 }
  }
}
```

The `ComFlowMode` constants must take the values 0 to `NumModes` - 1, because a mode indexes the
mode table. A project that renames or adds modes keeps them in that range, for example with no
explicit values. `configure()` asserts this (SVC-COMFLOWSPLITTER-058).

The component checks at compile time that `NumModes == ComFlowMode::NUM_CONSTANTS`, and that an
`OutputCounts` or `OutputStates` value fits in `FW_TLM_BUFFER_MAX_SIZE`. The roles, the
table types and the queue bounds are in `ComFlowSplitter.fpp`:

| Name | Definition | Meaning |
|---|---|---|
| `OutputRole` | `enum { OFF, BEST_EFFORT, PACING }` | Role of one output in one mode |
| `ModeRow` | `[NumOutputs] OutputRole` | Roles of all outputs in one mode |
| `ModeTable` | `[NumModes] ModeRow` | One row for each mode, indexed by the mode |
| `MinQueueDepth` | `4 + 4 * NumOutputs` | Smallest queue an instance accepts |
| `MaxQueuedStatuses` | `2` | Most statuses queued for one output |

`MinQueueDepth` counts the most messages that can be queued at once:

- one frame;
- for each output: one return, `MaxQueuedStatuses` statuses (a frame's FAILURE and the recovery
  SUCCESS) and one flush;
- one tick, one mode change and one ping.

The component enforces the statuses, the flushes, the tick and the mode change. The frame, the
returns and the ping are one each when upstream, the adapters and the health component keep their
protocols.

The copy pool, for example a `BufferManager`, needs one buffer of the largest frame size for
each output that is BEST_EFFORT in some mode. Each copy is one copy of the frame's bytes on the
component thread.

The topology sets the instance's queue size and passes the table to `configure()` once the ports
are connected. Do not call `configure()` from a `phase Fpp.ToCpp.Phases.configComponents` block:
the autocoded `setup()` runs that phase before `connectComponents()`, and `configure()` asserts on
the ports of Table 4.

```fpp
instance comFlowSplitter: Svc.ComFlowSplitter base id 0x4000 \
    queue size Svc.ComFlowSplitter.MinQueueDepth stack size Default.STACK_SIZE priority 100
```

```cpp
using Role = Svc::ComFlowSplitter_OutputRole;
static const Svc::ComFlowSplitter_ModeTable modeTable({
    Svc::ComFlowSplitter_ModeRow({Role::PACING, Role::BEST_EFFORT, Role::OFF, Role::OFF}),  // MODE_0
    Svc::ComFlowSplitter_ModeRow({Role::BEST_EFFORT, Role::PACING, Role::OFF, Role::OFF}),  // MODE_1
    Svc::ComFlowSplitter_ModeRow({Role::PACING, Role::OFF, Role::OFF, Role::OFF}),          // MODE_2
    Svc::ComFlowSplitter_ModeRow({Role::OFF, Role::PACING, Role::OFF, Role::OFF}),          // MODE_3
});
comFlowSplitter.configure(modeTable, Svc::ComFlowSplitterCfg::ComFlowMode::MODE_0);
```

| Setup item | Behavior | Requirements |
|---|---|---|
| `configure()` | Stores the table and the initial mode | SVC-COMFLOWSPLITTER-001 |
| `configure()` | Asserts unless each row has exactly one `PACING` | SVC-COMFLOWSPLITTER-002 |
| `configure()` | Asserts on an initial mode that is not a `ComFlowMode` constant | SVC-COMFLOWSPLITTER-003 |
| `configure()` | Asserts unless the `ComFlowMode` values are 0 to `NumModes` - 1 | SVC-COMFLOWSPLITTER-058 |
| `configure()` | Asserts on a queue depth below `MinQueueDepth` | SVC-COMFLOWSPLITTER-004 |
| `configure()` | Asserts on a port of Table 4 that is unconnected; an unconnected BEST_EFFORT output stays `NOT_READY` | SVC-COMFLOWSPLITTER-039, SVC-COMFLOWSPLITTER-040, SVC-COMFLOWSPLITTER-047 |
| `configure()` | Asserts when called twice; every handler asserts before `configure()` | SVC-COMFLOWSPLITTER-049 |

At start-up every output is `NOT_READY`, `m_flow` is `IDLE` and `m_upstreamWaiting` is true.

### 3.5. Port Handlers

#### `dataIn`

A frame is accepted only in `IDLE`, with a valid buffer, while `m_upstreamWaiting` is false.
Otherwise it asserts, because upstream sends one frame for each SUCCESS. If the PACING output is `READY` the
frame goes out (fan-out, below); otherwise it is held.

#### Fan-out

The component first takes a copy from `bufferAllocate` for each `READY` BEST_EFFORT output, and
fills it from the frame while it still owns the frame. It then sends the original to the PACING
output, then each copy. A connected BEST_EFFORT output that is not `READY` (`FrameDropped`), or whose
copy gets no buffer that fits (`CopyAllocationFailed`), is skipped and counted in `FramesDropped`.
An unconnected BEST_EFFORT output, or an unconnected `bufferAllocate`, is counted with no event.

#### `outDataReturnIn`

A return from an output with nothing out asserts. A copy is deallocated; the original goes upstream
on `dataReturnOut`, followed by a held PACING status.

#### `outComStatusIn`

The handler counts the status in `m_statusesQueued[i]` and queues `statusInternal(i)`. When
`MaxQueuedStatuses` are already queued for that output, it drops the status and counts it in
`StatusesDropped`. On the thread the status moves the output's state per Table 3, and an
unexpected status is counted. The PACING
output's status for the frame out goes upstream after the return. Any other status that makes the
PACING output `READY` releases a held frame, or sends one SUCCESS to a waiting upstream.

#### Frame completion

The frame completes when the PACING output has returned it and its status has gone upstream; a
FAILURE sets `m_upstreamWaiting`. A pending mode is then applied.

#### Applying a mode

The mode is applied in `IDLE` or `HOLDING`, and emits `ModeChanged`. If the new PACING output is
`READY`, a held frame goes out, or a waiting upstream gets one SUCCESS.

#### `SET_MODE`

The handler stores the mode, emits `ModeCommanded`, queues `setModeInternal` if it is not queued,
and completes `OK`, or `EXECUTION_ERROR` when its `setModeInternal` finds the queue full. On the thread, with a frame out
the mode becomes pending (`ModeChangePending`), or the mode in effect cancels a pending one
(`ModeChangeCanceled`). With no frame out, a mode other than the mode in effect is applied.

#### `schedIn`

Queues `schedInternal` if it is not queued. On the thread it reads `STATUS_TIMEOUT_TICKS`, writes
the telemetry and counts a tick while Table 5 holds. The count resets to 0 when Table 5 stops
holding. While the PACING output has not returned the frame out, it also counts the ticks of that
wait: at a non-zero `STATUS_TIMEOUT_TICKS` it emits `ReturnOverdue` once for the frame. The return
is still not timed out.

#### Status timeout

When `STATUS_TIMEOUT_TICKS` is non-zero and the count reaches it, FAILURE goes upstream and
`m_upstreamWaiting` is set. The frame completes, the old PACING output becomes `TIMED_OUT`, and the
pending mode is applied (`StatusTimeout`, `ModeChanged`). Its late status
then only moves its state.

#### `flushIn`

Counts the call in `m_flushCalls[i]`, and queues `flushInternal(i)` if it is not queued. On the
thread, output `i` as the PACING output of the mode in effect invokes a connected `flushOut` once.
Otherwise every counted call is added to `FlushesIgnored`.

#### `pingIn`

Replies on `pingOut` with the same key, if `pingOut` is connected.

#### Overflow hooks

Each runs in the caller's thread when its internal message finds the queue full. `statusInternal`
counts the status in `StatusesDropped`. `flushInternal`, `schedInternal` and `setModeInternal`
clear their queued flag, so that the next call queues again; a dropped flush keeps its calls
counted for the next `flushIn`. The `setModeInternal` hook also makes its `SET_MODE` complete
`EXECUTION_ERROR`.

## 4. Ground Interface

### 4.1. Commands

| Command | Arguments | Description |
|---|---|---|
| `SET_MODE` | `mode: Svc.ComFlowSplitterCfg.ComFlowMode` | Sets the mode at the next frame boundary; completes `OK` at once |

### 4.2. Parameters

| Name | Type | Default | Description |
|---|---|---|---|
| `STATUS_TIMEOUT_TICKS` | `U32` | 0 | `schedIn` ticks to wait for the old PACING output's status (Table 5), and for a return before `ReturnOverdue`; 0 waits for ever; a new value applies from the next tick. See the timing note and the warning under Table 6 |

### 4.3. Telemetry

Table 1 (section 2) lists the channels. `schedIn` writes them on each tick, on change.

### 4.4. Events

Table 2 (section 2) lists the events and their throttles. Their arguments:

| Event | Arguments |
|---|---|
| `ModeCommanded`, `ModeChangePending`, `ModeChangeCanceled` | mode |
| `ModeChanged` | old mode, new mode, trigger (`COMMAND`, `FRAME_COMPLETE`, `STATUS_TIMEOUT`) |
| `StatusTimeout`, `ReturnOverdue` | output, ticks |
| `FrameDropped` | output, output state |
| `CopyAllocationFailed` | output, bytes |
| `UnexpectedStatus` | output, status, output state |

## 5. Example Uses

The diagram shows one frame in a mode with two outputs:

- output 0, PACING: a synchronous `ComStub`;
- output 1, BEST_EFFORT: an adapter that returns at once and sends its status later.

```mermaid
sequenceDiagram
    participant up as Framer above
    participant cfs as comFlowSplitter
    participant bm as BufferManager
    participant a0 as Output 0, PACING
    participant a1 as Output 1, BEST_EFFORT
    up->>cfs: Frame F [dataIn]
    cfs->>bm: Copy buffer C [bufferAllocate]
    Note over cfs: Fill C from F
    cfs->>a0: F [outDataOut 0]
    a0-->>cfs: Return F [outDataReturnIn 0, queued]
    a0-->>cfs: SUCCESS [outComStatusIn 0, queued]
    cfs->>a1: C [outDataOut 1]
    a1-->>cfs: Return C [outDataReturnIn 1, queued]
    cfs->>up: Return F [dataReturnOut]
    cfs->>up: SUCCESS [comStatusOut]
    cfs->>bm: C [bufferDeallocate]
    a1-->>cfs: SUCCESS, later [outComStatusIn 1]
    Note over cfs: Output 1 is READY again, and nothing goes upstream
```

## 6. Idiosyncrasies

| Kind | Description |
|---|---|
| Deviation | On a status timeout the FAILURE sent upstream means the frame is late, not that it failed; the old PACING output may still send it. With `ComAggregator` packet spanning enabled, the aggregator then discards the rest of a packet that spans out of that frame: one packet is lost for each timeout, even if the late frame is sent. With spanning off, no data is lost. |
| Deviation | A `SET_MODE` with an undefined mode completes `FORMAT_ERROR`, from the generated command dispatch, not `VALIDATION_ERROR`. |
| Simplification | Several `SET_MODE` commands before the thread runs apply only the last mode; each still emits `ModeCommanded`. |
| Simplification | Several `flushIn` calls from one output before the thread runs invoke `flushOut` once; each ignored call is still counted. |
| Simplification | A missing return is never timed out: the adapter may still use the buffer. The stream stops on every output, and a `SET_MODE` stays pending. `ReturnOverdue` reports it when `STATUS_TIMEOUT_TICKS` is non-zero. Recovery needs the adapter to return the frame, or a reboot. |
| Limitation | A mode whose PACING output is not `READY` holds the next frame. Every output, BEST_EFFORT ones included, gets nothing until that output sends SUCCESS or a later `SET_MODE` names a mode with a ready PACING output. The status timeout does not apply to a held frame. Check the new PACING output's `States` entry before commanding the mode. |
| Limitation | All sends run on the component thread. A synchronous BEST_EFFORT adapter's send time adds to each frame and delays the PACING output's return, its status and health pings. For example, a `ComStub` over TCP to a connected peer that does not read blocks for up to `RETRY_LIMIT` (10) x `SOCKET_SEND_TIMEOUT_SECONDS` (1 s) = 10 s for each copy, and with no limit on VxWorks, where no send timeout is set. That is longer than common health FATAL limits. Use an asynchronous adapter for any BEST_EFFORT output that can block. |
| Limitation | An output may send one status before its return; it is held until the return. A second status before the return is unexpected and dropped. So an adapter that sends FAILURE and then its recovery SUCCESS before it returns the frame stays `NOT_READY`. Adapters that keep the Communication Adapter Interface order (return, then status) do not do this. |
| Simplification | A `schedIn` that is never invoked leaves the status timeout off and the telemetry unwritten; the deployment's rate group owns that wiring. |
| Alternative | `Svc.BufferRepeater` copies buffers, but it carries no `ComCfg.FrameContext` and has no status protocol, so it is not used. |
| Out of scope | The receive path: each adapter's `dataOut` and `dataReturnIn` connect to the receive chain directly. |

## 7. Tests

### 7.1. Unit-test list

The tester simulates three kinds of output:

- a synchronous `ComStub`-style output, which returns and sends its status inside the send;
- an asynchronous output;
- an output that returns at once and sends its status later.

The `TEST_P` tests run once with each kind on every output. The other tests set the kind that
their behavior needs on each output they use, or use the synchronous kind. `setModeBurst`,
`flushFromOthers`, `telemetryCounts` and `badFrameAsserts` send frames or change the mode with the
synchronous kind only. The `randomized` test picks a random kind for each output and a random mode
table, so any output may pace.

Coverage target: 95% of lines in the unit tests.

| Test | Description | Requirements |
|---|---|---|
| `configureStoresTable` | The initial mode and its roles route the first frame. | SVC-COMFLOWSPLITTER-001 |
| `configureAssertsPacingCount` | A row with zero or two PACING outputs asserts. | SVC-COMFLOWSPLITTER-002 |
| `configureAssertsInitialMode` | An initial mode that is not a `ComFlowMode` constant asserts. | SVC-COMFLOWSPLITTER-003 |
| `configureAssertsPorts` | Each unconnected Table 4 port, and an unconnected PACING output, asserts. | SVC-COMFLOWSPLITTER-039, SVC-COMFLOWSPLITTER-047 |
| `unconnectedBestEffort` | An unconnected BEST_EFFORT output stays NOT_READY; its copies are counted, with no event. | SVC-COMFLOWSPLITTER-040, SVC-COMFLOWSPLITTER-054 |
| `optionalPortsUnconnected` | Unconnected `flushOut` and `pingOut` cause no call and no assert. | SVC-COMFLOWSPLITTER-035, SVC-COMFLOWSPLITTER-036, SVC-COMFLOWSPLITTER-038 |
| `configureOnce` | A second `configure()`, and any input before `configure()`, asserts. | SVC-COMFLOWSPLITTER-049 |
| `telemetrySizeCheck` | Inspection: the static_assert on the telemetry array size is present. | SVC-COMFLOWSPLITTER-045 |
| `configureAssertsQueueDepth` | A queue one shorter than `MinQueueDepth` asserts. | SVC-COMFLOWSPLITTER-004 |
| `startupSuccess` | Every output starts NOT_READY; only the PACING start-up SUCCESS goes upstream, once. | SVC-COMFLOWSPLITTER-017, SVC-COMFLOWSPLITTER-018, SVC-COMFLOWSPLITTER-052 |
| `nominalFrame` | A frame reaches the PACING output; its return and status go upstream in order. | SVC-COMFLOWSPLITTER-006, SVC-COMFLOWSPLITTER-015, SVC-COMFLOWSPLITTER-016 |
| `holdUntilPacingReady` | A frame waits for the PACING output's SUCCESS, then goes out with its copies. | SVC-COMFLOWSPLITTER-007, SVC-COMFLOWSPLITTER-009 |
| `copiesToReadyBestEffort` | Each ready BEST_EFFORT output gets an equal copy in its own buffer. | SVC-COMFLOWSPLITTER-008, SVC-COMFLOWSPLITTER-012, SVC-COMFLOWSPLITTER-014 |
| `copiesFilledBeforePacingSend` | A PACING output that changes the bytes in its send leaves every copy equal to the input. | SVC-COMFLOWSPLITTER-014 |
| `offAndNotReadyGetNothing` | OFF, NOT_READY, BUSY and TIMED_OUT outputs get no frame. | SVC-COMFLOWSPLITTER-010 |
| `bestEffortDropsCounted` | A BEST_EFFORT output not ready increments its `FramesDropped` entry and emits `FrameDropped`. | SVC-COMFLOWSPLITTER-011, SVC-COMFLOWSPLITTER-030 |
| `copyAllocationFails` | An invalid or short buffer drops the copy, warns, and the frame still goes out. | SVC-COMFLOWSPLITTER-013, SVC-COMFLOWSPLITTER-030 |
| `noAllocatorNoCopies` | With `bufferAllocate` unconnected, copies are dropped and counted with no event. | SVC-COMFLOWSPLITTER-011, SVC-COMFLOWSPLITTER-046 |
| `slowBestEffortNoStall` | A BEST_EFFORT output that never answers does not delay upstream. | SVC-COMFLOWSPLITTER-042 |
| `returnDuringSend` | A return and status inside the send are handled after the send, in order. | SVC-COMFLOWSPLITTER-048 |
| `statusBeforeReturn` | A status before the return, SUCCESS or FAILURE, PACING or BEST_EFFORT, is held until the return. | SVC-COMFLOWSPLITTER-015, SVC-COMFLOWSPLITTER-016 |
| `pacingFailureAndRecovery` | FAILURE goes upstream; the recovery SUCCESS goes upstream once. | SVC-COMFLOWSPLITTER-016, SVC-COMFLOWSPLITTER-018 |
| `bestEffortFailureStaysLocal` | A BEST_EFFORT FAILURE and recovery change only that output's state. | SVC-COMFLOWSPLITTER-017, SVC-COMFLOWSPLITTER-019 |
| `statesTelemetry` | `States` shows every output's state, OFF outputs included. | SVC-COMFLOWSPLITTER-019 |
| `unexpectedStatus` | A status that does not apply is counted, warned and changes nothing. | SVC-COMFLOWSPLITTER-020 |
| `statusFromUnconnectedOutput` | A status from an output with `outDataOut` unconnected is counted and changes nothing. | SVC-COMFLOWSPLITTER-055 |
| `returnWithNothingOutAsserts` | A return on an output with nothing out asserts. | SVC-COMFLOWSPLITTER-021 |
| `secondFrameAsserts` | A frame while one is held or out asserts. | SVC-COMFLOWSPLITTER-022 |
| `badFrameAsserts` | An invalid frame, or a frame while upstream awaits start-up or recovery, asserts. | SVC-COMFLOWSPLITTER-050 |
| `statusQueueOverflow` | Statuses beyond `MaxQueuedStatuses` for one output are dropped and counted; another output's status still gets through. | SVC-COMFLOWSPLITTER-023 |
| `fullQueueNoAssert` | On a full queue no input asserts, `SET_MODE` completes `EXECUTION_ERROR`, and later inputs work. | SVC-COMFLOWSPLITTER-057 |
| `modeOnlyByCommand` | No sequence of frames, statuses or flushes changes the mode. | SVC-COMFLOWSPLITTER-024 |
| `setModeIdle` | In IDLE the mode applies at once with trigger `COMMAND`. | SVC-COMFLOWSPLITTER-025, SVC-COMFLOWSPLITTER-028, SVC-COMFLOWSPLITTER-030 |
| `setModeHolding` | In HOLDING the mode applies at once and the frame goes out under it. | SVC-COMFLOWSPLITTER-025 |
| `setModeOut` | With a frame out the mode is pending, then applies at `FRAME_COMPLETE`. | SVC-COMFLOWSPLITTER-026, SVC-COMFLOWSPLITTER-030 |
| `setModeReplaceAndCancel` | A second mode replaces the pending one; the mode in effect cancels it. | SVC-COMFLOWSPLITTER-027, SVC-COMFLOWSPLITTER-030, SVC-COMFLOWSPLITTER-041 |
| `setModeBurst` | Several commands before dispatch apply only the last mode. | SVC-COMFLOWSPLITTER-027, SVC-COMFLOWSPLITTER-028 |
| `setModeUndefined` | An undefined mode completes `FORMAT_ERROR` and the mode is unchanged. | SVC-COMFLOWSPLITTER-029 |
| `setModeWakesUpstream` | A mode with a ready PACING output sends a waiting upstream one SUCCESS. | SVC-COMFLOWSPLITTER-018, SVC-COMFLOWSPLITTER-025 |
| `pacerBusyWithCopyAtModeChange` | A new PACING output busy with a copy wakes a waiting upstream on its SUCCESS. | SVC-COMFLOWSPLITTER-018 |
| `timeoutConditions` | Ticks count only with a pending pacer change, a return, and no status. | SVC-COMFLOWSPLITTER-031 |
| `timeoutZeroWaits` | With `STATUS_TIMEOUT_TICKS` 0 no number of ticks times out. | SVC-COMFLOWSPLITTER-032 |
| `timeoutParamChange` | A new value applies from the next tick; one below the count expires then. | SVC-COMFLOWSPLITTER-051 |
| `timeoutCountResets` | A late status, or a canceled mode, resets the count; a later timeout waits in full. | SVC-COMFLOWSPLITTER-053 |
| `timeoutExpires` | At the tick count FAILURE goes upstream, the mode applies, then recovery SUCCESS. | SVC-COMFLOWSPLITTER-032, SVC-COMFLOWSPLITTER-033 |
| `lateStatusAfterTimeout` | The late status only moves the old output's state. | SVC-COMFLOWSPLITTER-033, SVC-COMFLOWSPLITTER-019 |
| `lateSuccessPacesAgain` | A timed-out output's late SUCCESS releases a held frame, or wakes a waiting upstream, when it paces again. | SVC-COMFLOWSPLITTER-018, SVC-COMFLOWSPLITTER-019 |
| `missingReturnNeverTimesOut` | Without a return no number of ticks times out; `ReturnOverdue` reports it once for each frame. | SVC-COMFLOWSPLITTER-034, SVC-COMFLOWSPLITTER-056 |
| `flushFromPacing` | A PACING `flushIn` invokes `flushOut` once; a message whose call an earlier message took invokes nothing. | SVC-COMFLOWSPLITTER-035 |
| `flushFromOthers` | Each ignored `flushIn` call, several before one dispatch included, increments `FlushesIgnored`. | SVC-COMFLOWSPLITTER-036 |
| `telemetryCounts` | Each Table 1 channel is written on a tick and matches the frames sent. | SVC-COMFLOWSPLITTER-037 |
| `ping` | `pingIn` is answered on `pingOut` with the same key. | SVC-COMFLOWSPLITTER-038 |
| `randomized` | A rule-based run of frames, statuses, modes and ticks keeps every rule, and reaches frames, mode changes and timeouts. | SVC-COMFLOWSPLITTER-006 to SVC-COMFLOWSPLITTER-036 |
| `configOverride` | Inspection: a project override of `ComFlowSplitterCfg.fpp` builds with other counts and names, and `rg -nw 'MODE_0\|MODE_1\|MODE_2\|MODE_3' Svc/ComFlowSplitter/ComFlowSplitter.?pp` finds nothing. The default-config unit tests cannot catch a default mode name in the code. | SVC-COMFLOWSPLITTER-044 |
| `modeValuesCheck` | Inspection: `configure()` asserts that each value 0 to `NumModes` - 1 is a `ComFlowMode` constant. The default configuration cannot fail it. | SVC-COMFLOWSPLITTER-058 |

### 7.2. System tests

Run in a test topology with two `Svc.ComStub` outputs, A and B, and the modes `A_PACES` (B
BEST_EFFORT) and `B_PACES` (A OFF).

| Test | Description | Requirements |
|---|---|---|
| `ST-1` | In `A_PACES` the ground system receives every frame through output A. | SVC-COMFLOWSPLITTER-006, SVC-COMFLOWSPLITTER-015, SVC-COMFLOWSPLITTER-016, SVC-COMFLOWSPLITTER-043 |
| `ST-2` | In `A_PACES` output B receives a copy of each frame. | SVC-COMFLOWSPLITTER-008, SVC-COMFLOWSPLITTER-043 |
| `ST-3` | A mode switch each way during traffic loses no frame on the new PACING output. | SVC-COMFLOWSPLITTER-025, SVC-COMFLOWSPLITTER-026 |
| `ST-4` | A flush from output B reaches `flushOut` only in `B_PACES`. | SVC-COMFLOWSPLITTER-035, SVC-COMFLOWSPLITTER-036 |
| Inspection | The FPP model's upstream ports match `Svc/Interfaces/Com.fpp`'s transmit side. | SVC-COMFLOWSPLITTER-005 |

Coverage target on the target system: 75% of lines. These paths are not covered there; the unit
tests cover them:

- the `configure()` asserts (SVC-COMFLOWSPLITTER-002, SVC-COMFLOWSPLITTER-003, SVC-COMFLOWSPLITTER-004, SVC-COMFLOWSPLITTER-039, SVC-COMFLOWSPLITTER-047, SVC-COMFLOWSPLITTER-049);
- the `dataIn` and return asserts (SVC-COMFLOWSPLITTER-021, SVC-COMFLOWSPLITTER-022, SVC-COMFLOWSPLITTER-050);
- the status cap and the queue-full hooks (SVC-COMFLOWSPLITTER-023, SVC-COMFLOWSPLITTER-057).

They need a mis-wired topology or a full queue, which a test-as-you-fly run cannot force. The
system test plan carries these targets once it exists.

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/ComFlowSplitter/checks/index.html)
