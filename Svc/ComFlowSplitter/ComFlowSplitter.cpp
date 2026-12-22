// ======================================================================
// \title  ComFlowSplitter.cpp
// \author djbyrne
// \brief  cpp file for ComFlowSplitter component implementation class
// ======================================================================

#include "Svc/ComFlowSplitter/ComFlowSplitter.hpp"

#include <limits>

#include "Fw/Types/Assert.hpp"

namespace Svc {

static_assert(static_cast<FwSizeType>(ComFlowSplitterCfg::NumModes) ==
                  static_cast<FwSizeType>(ComFlowSplitterCfg::ComFlowMode::NUM_CONSTANTS),
              "Svc.ComFlowSplitterCfg.NumModes must equal the number of ComFlowMode constants");
static_assert(ComFlowSplitterCfg::NumOutputs > 0, "Svc.ComFlowSplitterCfg.NumOutputs must be at least 1");
static_assert(static_cast<FwSizeType>(ComFlowSplitter_OutputCounts::SERIALIZED_SIZE) <=
                  static_cast<FwSizeType>(FW_TLM_BUFFER_MAX_SIZE),
              "Svc.ComFlowSplitterCfg.NumOutputs is too large: an OutputCounts channel exceeds FW_TLM_BUFFER_MAX_SIZE");
static_assert(static_cast<FwSizeType>(ComFlowSplitter_OutputStates::SERIALIZED_SIZE) <=
                  static_cast<FwSizeType>(FW_TLM_BUFFER_MAX_SIZE),
              "Svc.ComFlowSplitterCfg.NumOutputs is too large: an OutputStates channel exceeds FW_TLM_BUFFER_MAX_SIZE");

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

// The mode members start at the first ComFlowMode constant: a project override renames the modes
ComFlowSplitter ::ComFlowSplitter(const char* const compName)
    : ComFlowSplitterComponentBase(compName),
      m_table(),
      m_pacing(),
      m_configured(false),
      m_mode(ComFlowSplitterCfg::ComFlowMode().e),
      m_pendingMode(ComFlowSplitterCfg::ComFlowMode().e),
      m_modePending(false),
      m_flow(FlowState::IDLE),
      m_frame(),
      m_context(),
      m_pacer(0),
      m_pacerReturned(false),
      m_upstreamWaiting(true),
      m_timeoutTicks(0),
      m_returnTicks(0),
      m_returnOverdue(false),
      m_states(),
      m_awaitReturn(),
      m_awaitStatus(),
      m_earlyStatus(),
      m_copies(),
      m_framesSent(),
      m_framesDropped(),
      m_flushesIgnored(),
      m_unexpectedStatuses(),
      m_requestedMode(ComFlowSplitterCfg::ComFlowMode().e),
      m_setModeQueued(false),
      m_schedQueued(false),
      m_flushQueued(),
      m_flushCalls(),
      m_statusesQueued(),
      m_statusesDropped(0),
      m_setModeOverflow(false) {
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        this->m_states[i] = ComFlowSplitter_OutputState::NOT_READY;
        this->m_earlyStatus[i] = Fw::Success::FAILURE;
    }
}

ComFlowSplitter ::~ComFlowSplitter() {}

void ComFlowSplitter ::configure(const ComFlowSplitter_ModeTable& table,
                                 const ComFlowSplitterCfg::ComFlowMode& initialMode) {
    FW_ASSERT(!this->m_configured);
    // A mode indexes m_table and m_pacing: with NUM_MODES constants, all of 0 to NUM_MODES - 1
    // valid means the values are exactly those
    for (FwSizeType mode = 0; mode < NUM_MODES; mode++) {
        const bool defined =
            ComFlowSplitterCfg::ComFlowMode::isValid(static_cast<ComFlowSplitterCfg::ComFlowMode::SerialType>(mode));
        FW_ASSERT(defined, static_cast<FwAssertArgType>(mode));
    }
    FW_ASSERT(initialMode.isValid(), static_cast<FwAssertArgType>(initialMode.e));
    const FwSizeType depth = this->m_queue.getDepth();
    FW_ASSERT(depth >= MIN_QUEUE_DEPTH, static_cast<FwAssertArgType>(depth));
    // Ports that configure() requires (SDD Table 4)
    FW_ASSERT(this->isConnected_dataReturnOut_OutputPort(0));
    FW_ASSERT(this->isConnected_comStatusOut_OutputPort(0));
    FW_ASSERT(!this->isConnected_bufferAllocate_OutputPort(0) || this->isConnected_bufferDeallocate_OutputPort(0));
    for (FwSizeType mode = 0; mode < NUM_MODES; mode++) {
        FwIndexType pacing = 0;
        FwIndexType pacingCount = 0;
        for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
            if (table[mode][static_cast<FwSizeType>(i)] == ComFlowSplitter_OutputRole::PACING) {
                pacing = i;
                pacingCount++;
            }
        }
        FW_ASSERT(pacingCount == 1, static_cast<FwAssertArgType>(mode), static_cast<FwAssertArgType>(pacingCount));
        FW_ASSERT(this->isConnected_outDataOut_OutputPort(pacing), static_cast<FwAssertArgType>(mode),
                  static_cast<FwAssertArgType>(pacing));
        this->m_pacing[mode] = pacing;
    }
    this->m_table = table;
    this->m_mode = initialMode.e;
    this->m_requestedMode = initialMode.e;
    this->m_configured = true;
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void ComFlowSplitter ::dataIn_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) {
    FW_ASSERT(this->m_configured);
    // Upstream sends one frame for each SUCCESS, so a second frame, or a frame before the
    // SUCCESS, is a wiring or protocol error upstream
    FW_ASSERT(this->m_flow == FlowState::IDLE, static_cast<FwAssertArgType>(this->m_flow));
    FW_ASSERT(!this->m_upstreamWaiting);
    FW_ASSERT(data.isValid(), static_cast<FwAssertArgType>(data.getSize()));
    this->m_frame = data;
    this->m_context = context;
    this->m_flow = FlowState::HOLDING;
    if (this->m_states[this->pacingOutput(this->m_mode)] == ComFlowSplitter_OutputState::READY) {
        this->fanOut();
    }
}

void ComFlowSplitter ::flushIn_handler(FwIndexType portNum, U32 context) {
    FW_ASSERT(this->m_configured);
    FW_ASSERT((portNum >= 0) && (portNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(portNum));
    this->m_flushCalls[portNum]++;
    bool expected = false;
    if (this->m_flushQueued[portNum].compare_exchange_strong(expected, true)) {
        this->flushInternal_internalInterfaceInvoke(portNum);
    }
}

void ComFlowSplitter ::outComStatusIn_handler(FwIndexType portNum, Fw::Success& condition) {
    FW_ASSERT(this->m_configured);
    FW_ASSERT((portNum >= 0) && (portNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(portNum));
    // An adapter that follows the protocol queues at most MAX_QUEUED_STATUSES; the cap keeps
    // MinQueueDepth true whatever it sends, so the asserting inputs always find room
    if (this->m_statusesQueued[portNum].fetch_add(1) >= MAX_QUEUED_STATUSES) {
        this->m_statusesQueued[portNum]--;
        this->m_statusesDropped++;
        return;
    }
    this->statusInternal_internalInterfaceInvoke(portNum, condition);
}

void ComFlowSplitter ::outDataReturnIn_handler(FwIndexType portNum,
                                               Fw::Buffer& data,
                                               const ComCfg::FrameContext& context) {
    FW_ASSERT(this->m_configured);
    FW_ASSERT((portNum >= 0) && (portNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(portNum));
    // Each send is returned once: a return with nothing out is a broken adapter
    FW_ASSERT(this->m_awaitReturn[portNum], static_cast<FwAssertArgType>(portNum));
    this->m_awaitReturn[portNum] = false;
    if (this->m_copies[portNum].isValid()) {
        // Deallocate the buffer as allocated: the adapter returns the same storage
        this->bufferDeallocate_out(0, this->m_copies[portNum]);
        this->m_copies[portNum] = Fw::Buffer();
    } else {
        // The original: only the PACING output of the frame out holds it
        FW_ASSERT(this->m_flow == FlowState::OUT, static_cast<FwAssertArgType>(this->m_flow));
        FW_ASSERT(portNum == this->m_pacer, static_cast<FwAssertArgType>(portNum),
                  static_cast<FwAssertArgType>(this->m_pacer));
        this->m_pacerReturned = true;
        this->dataReturnOut_out(0, this->m_frame, this->m_context);
    }
    if (!this->m_awaitStatus[portNum]) {
        // The status came first and was held
        this->resolveOutput(portNum, this->m_earlyStatus[portNum]);
    }
}

void ComFlowSplitter ::pingIn_handler(FwIndexType portNum, U32 key) {
    FW_ASSERT(this->m_configured);
    if (this->isConnected_pingOut_OutputPort(0)) {
        this->pingOut_out(0, key);
    }
}

void ComFlowSplitter ::schedIn_handler(FwIndexType portNum, U32 context) {
    FW_ASSERT(this->m_configured);
    bool expected = false;
    if (this->m_schedQueued.compare_exchange_strong(expected, true)) {
        this->schedInternal_internalInterfaceInvoke();
    }
}

// ----------------------------------------------------------------------
// Handler implementations for internal interfaces
// ----------------------------------------------------------------------

void ComFlowSplitter ::statusInternal_internalInterfaceHandler(FwIndexType outputNum, const Fw::Success& status) {
    FW_ASSERT(this->m_configured);
    FW_ASSERT((outputNum >= 0) && (outputNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(outputNum));
    this->m_statusesQueued[outputNum]--;
    const FwIndexType portNum = outputNum;
    const Fw::Success condition = status;
    // A status can follow radio input, so a status that does not apply is counted, not asserted
    if (!this->isConnected_outDataOut_OutputPort(portNum)) {
        this->unexpectedStatus(portNum, condition.e);
        return;
    }
    const bool success = (condition.e == Fw::Success::SUCCESS);
    switch (this->m_states[portNum]) {
        case ComFlowSplitter_OutputState::NOT_READY:
            // Start-up or recovery SUCCESS
            if (success) {
                this->m_states[portNum] = ComFlowSplitter_OutputState::READY;
                this->outputReady(portNum);
            } else {
                this->unexpectedStatus(portNum, condition.e);
            }
            break;
        case ComFlowSplitter_OutputState::BUSY:
            if (!this->m_awaitStatus[portNum]) {
                // A second status for one send
                this->unexpectedStatus(portNum, condition.e);
            } else if (this->m_awaitReturn[portNum]) {
                // The status came before the return: hold it until the return
                this->m_awaitStatus[portNum] = false;
                this->m_earlyStatus[portNum] = condition.e;
            } else {
                this->m_awaitStatus[portNum] = false;
                this->resolveOutput(portNum, condition.e);
            }
            break;
        case ComFlowSplitter_OutputState::TIMED_OUT:
            // The late status of a timed-out frame only moves the output's state
            this->m_awaitStatus[portNum] = false;
            this->m_states[portNum] =
                success ? ComFlowSplitter_OutputState::READY : ComFlowSplitter_OutputState::NOT_READY;
            if (success) {
                this->outputReady(portNum);
            }
            break;
        case ComFlowSplitter_OutputState::READY:
            // Nothing is out to this output
            this->unexpectedStatus(portNum, condition.e);
            break;
        default:
            FW_ASSERT(0, static_cast<FwAssertArgType>(this->m_states[portNum]));
            break;
    }
}

void ComFlowSplitter ::flushInternal_internalInterfaceHandler(FwIndexType outputNum) {
    FW_ASSERT(this->m_configured);
    FW_ASSERT((outputNum >= 0) && (outputNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(outputNum));
    this->m_flushQueued[outputNum] = false;
    const U32 calls = this->m_flushCalls[outputNum].exchange(0);
    // A call that arrives between the flag reset and the exchange queues another message, and
    // this one takes its count. That message then finds no call
    if (calls == 0) {
        return;
    }
    if ((outputNum == this->pacingOutput(this->m_mode)) && this->isConnected_flushOut_OutputPort(0)) {
        this->flushOut_out(0, 0);
    } else {
        this->m_flushesIgnored[outputNum] += calls;
    }
}

void ComFlowSplitter ::schedInternal_internalInterfaceHandler() {
    FW_ASSERT(this->m_configured);
    this->m_schedQueued = false;
    // Every validity but VALID gives 0, the default: UNINIT before loadParameters(), which turns
    // an unreadable stored value into DEFAULT
    Fw::ParamValid valid = Fw::ParamValid::INVALID;
    const U32 timeoutTicks = this->paramGet_STATUS_TIMEOUT_TICKS(valid);
    this->checkReturnOverdue(timeoutTicks);
    if (this->timeoutCounting()) {
        if (this->m_timeoutTicks < std::numeric_limits<U32>::max()) {
            this->m_timeoutTicks++;
        }
        if ((timeoutTicks != 0) && (this->m_timeoutTicks >= timeoutTicks)) {
            this->expireTimeout(timeoutTicks);
        }
    } else {
        this->m_timeoutTicks = 0;
    }
    this->writeTelemetry();
}

void ComFlowSplitter ::setModeInternal_internalInterfaceHandler() {
    FW_ASSERT(this->m_configured);
    this->m_setModeQueued = false;
    const ComFlowSplitterCfg::ComFlowMode::T mode = this->m_requestedMode.load();
    // The command dispatch accepts only defined modes
    const bool defined =
        ComFlowSplitterCfg::ComFlowMode::isValid(static_cast<ComFlowSplitterCfg::ComFlowMode::SerialType>(mode));
    FW_ASSERT(defined, static_cast<FwAssertArgType>(mode));
    if (this->m_flow == FlowState::OUT) {
        if (mode != this->m_mode) {
            this->m_pendingMode = mode;
            this->m_modePending = true;
            this->log_ACTIVITY_LO_ModeChangePending(mode);
        } else if (this->m_modePending) {
            this->m_modePending = false;
            this->log_ACTIVITY_LO_ModeChangeCanceled(this->m_pendingMode);
        }
        this->resetTimeoutUnlessCounting();
    } else if (mode != this->m_mode) {
        this->applyMode(mode, ComFlowSplitter_ModeChangeTrigger::COMMAND);
    }
}

// ----------------------------------------------------------------------
// Overflow hooks for internal interfaces
// ----------------------------------------------------------------------

void ComFlowSplitter ::statusInternal_overflowHook(FwIndexType outputNum, const Fw::Success& status) {
    FW_ASSERT((outputNum >= 0) && (outputNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(outputNum));
    this->m_statusesQueued[outputNum]--;
    this->m_statusesDropped++;
}

void ComFlowSplitter ::flushInternal_overflowHook(FwIndexType outputNum) {
    FW_ASSERT((outputNum >= 0) && (outputNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(outputNum));
    this->m_flushQueued[outputNum] = false;
}

void ComFlowSplitter ::schedInternal_overflowHook() {
    this->m_schedQueued = false;
}

void ComFlowSplitter ::setModeInternal_overflowHook() {
    this->m_setModeQueued = false;
    this->m_setModeOverflow = true;
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void ComFlowSplitter ::SET_MODE_cmdHandler(FwOpcodeType opCode,
                                           U32 cmdSeq,
                                           const ComFlowSplitterCfg::ComFlowMode& mode) {
    FW_ASSERT(this->m_configured);
    this->m_requestedMode = mode.e;
    this->log_ACTIVITY_LO_ModeCommanded(mode);
    Fw::CmdResponse response = Fw::CmdResponse::OK;
    bool expected = false;
    if (this->m_setModeQueued.compare_exchange_strong(expected, true)) {
        // The overflow hook runs inside the invoke, in this thread
        this->m_setModeOverflow = false;
        this->setModeInternal_internalInterfaceInvoke();
        if (this->m_setModeOverflow) {
            response = Fw::CmdResponse::EXECUTION_ERROR;
        }
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

ComFlowSplitter_OutputRole ComFlowSplitter ::role(ComFlowSplitterCfg::ComFlowMode::T mode,
                                                  FwIndexType outputNum) const {
    FW_ASSERT(static_cast<FwSizeType>(mode) < NUM_MODES, static_cast<FwAssertArgType>(mode));
    return this->m_table[static_cast<FwSizeType>(mode)][static_cast<FwSizeType>(outputNum)];
}

FwIndexType ComFlowSplitter ::pacingOutput(ComFlowSplitterCfg::ComFlowMode::T mode) const {
    FW_ASSERT(static_cast<FwSizeType>(mode) < NUM_MODES, static_cast<FwAssertArgType>(mode));
    return this->m_pacing[static_cast<FwSizeType>(mode)];
}

void ComFlowSplitter ::fanOut() {
    FW_ASSERT(this->m_flow == FlowState::HOLDING, static_cast<FwAssertArgType>(this->m_flow));
    const FwIndexType pacer = this->pacingOutput(this->m_mode);
    FW_ASSERT(this->m_states[pacer] == ComFlowSplitter_OutputState::READY, static_cast<FwAssertArgType>(pacer));
    // Fill the copies while the component still owns the frame. A copy still out from an earlier
    // frame is not this frame's, so only the outputs marked here get one
    bool copied[NUM_OUTPUTS] = {};
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        if (this->role(this->m_mode, i) == ComFlowSplitter_OutputRole::BEST_EFFORT) {
            copied[i] = this->takeCopy(i);
        }
    }
    this->m_pacer = pacer;
    this->m_pacerReturned = false;
    this->m_returnTicks = 0;
    this->m_returnOverdue = false;
    this->m_flow = FlowState::OUT;
    this->markSent(pacer);
    // The adapter may change the buffer object it is given, so it gets its own
    Fw::Buffer frame = this->m_frame;
    this->outDataOut_out(pacer, frame, this->m_context);
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        // No output state changes during a send: every return and status is queued
        if (copied[i]) {
            this->markSent(i);
            Fw::Buffer copy = this->m_copies[i];
            this->outDataOut_out(i, copy, this->m_context);
        }
    }
}

bool ComFlowSplitter ::takeCopy(FwIndexType outputNum) {
    FW_ASSERT((outputNum >= 0) && (outputNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(outputNum));
    const FwSizeType size = this->m_frame.getSize();
    // An absent output, or no allocator, is counted with no event (SDD section 3.5, Fan-out)
    if (!this->isConnected_outDataOut_OutputPort(outputNum) || !this->isConnected_bufferAllocate_OutputPort(0)) {
        this->m_framesDropped[outputNum]++;
        return false;
    }
    if (this->m_states[outputNum] != ComFlowSplitter_OutputState::READY) {
        this->m_framesDropped[outputNum]++;
        this->log_WARNING_LO_FrameDropped(outputNum, this->m_states[outputNum]);
        return false;
    }
    // A READY output has returned its last copy
    FW_ASSERT(!this->m_copies[outputNum].isValid(), static_cast<FwAssertArgType>(outputNum));
    Fw::Buffer copy = this->bufferAllocate_out(0, size);
    if (!copy.isValid() || (copy.getSize() < size)) {
        if (copy.getData() != nullptr) {
            // Return a short but real allocation rather than leak it
            this->bufferDeallocate_out(0, copy);
        }
        this->m_framesDropped[outputNum]++;
        this->log_WARNING_LO_CopyAllocationFailed(outputNum, size);
        return false;
    }
    auto serializer = copy.getSerializer();
    const Fw::SerializeStatus status =
        serializer.serializeFrom(this->m_frame.getData(), size, Fw::Serialization::OMIT_LENGTH);
    FW_ASSERT(status == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(status));
    copy.setSize(size);
    this->m_copies[outputNum] = copy;
    return true;
}

void ComFlowSplitter ::markSent(FwIndexType outputNum) {
    FW_ASSERT((outputNum >= 0) && (outputNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(outputNum));
    this->m_states[outputNum] = ComFlowSplitter_OutputState::BUSY;
    this->m_awaitReturn[outputNum] = true;
    this->m_awaitStatus[outputNum] = true;
    this->m_framesSent[outputNum]++;
}

void ComFlowSplitter ::resolveOutput(FwIndexType outputNum, Fw::Success::T status) {
    FW_ASSERT((outputNum >= 0) && (outputNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(outputNum));
    const bool success = (status == Fw::Success::SUCCESS);
    this->m_states[outputNum] = success ? ComFlowSplitter_OutputState::READY : ComFlowSplitter_OutputState::NOT_READY;
    if ((this->m_flow == FlowState::OUT) && (outputNum == this->m_pacer)) {
        // The PACING output of the frame out, which was READY when sent and so holds no copy:
        // its status goes upstream, after the return. It goes before completeFrame(), which may
        // send the recovery SUCCESS; no input is handled in between, since every input is queued
        Fw::Success upstreamStatus = status;
        this->comStatusOut_out(0, upstreamStatus);
        this->completeFrame(status, ComFlowSplitter_ModeChangeTrigger::FRAME_COMPLETE);
    } else if (success) {
        this->outputReady(outputNum);
    }
}

void ComFlowSplitter ::outputReady(FwIndexType outputNum) {
    FW_ASSERT((outputNum >= 0) && (outputNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(outputNum));
    if (outputNum != this->pacingOutput(this->m_mode)) {
        return;
    }
    if (this->m_flow == FlowState::HOLDING) {
        this->fanOut();
    } else if ((this->m_flow == FlowState::IDLE) && this->m_upstreamWaiting) {
        this->m_upstreamWaiting = false;
        Fw::Success success = Fw::Success::SUCCESS;
        this->comStatusOut_out(0, success);
    }
}

void ComFlowSplitter ::completeFrame(Fw::Success::T status, ComFlowSplitter_ModeChangeTrigger::T trigger) {
    this->m_flow = FlowState::IDLE;
    this->m_frame = Fw::Buffer();
    this->m_upstreamWaiting = (status != Fw::Success::SUCCESS);
    this->m_timeoutTicks = 0;
    if (this->m_modePending) {
        this->m_modePending = false;
        this->applyMode(this->m_pendingMode, trigger);
    }
}

void ComFlowSplitter ::applyMode(ComFlowSplitterCfg::ComFlowMode::T mode,
                                 ComFlowSplitter_ModeChangeTrigger::T trigger) {
    FW_ASSERT(this->m_flow != FlowState::OUT, static_cast<FwAssertArgType>(this->m_flow));
    const ComFlowSplitterCfg::ComFlowMode::T oldMode = this->m_mode;
    this->m_mode = mode;
    this->log_ACTIVITY_HI_ModeChanged(oldMode, mode, trigger);
    const FwIndexType pacer = this->pacingOutput(mode);
    if (this->m_states[pacer] == ComFlowSplitter_OutputState::READY) {
        this->outputReady(pacer);
    }
}

bool ComFlowSplitter ::timeoutCounting() const {
    return (this->m_flow == FlowState::OUT) && this->m_modePending &&
           (this->pacingOutput(this->m_pendingMode) != this->m_pacer) && this->m_pacerReturned &&
           this->m_awaitStatus[this->m_pacer];
}

void ComFlowSplitter ::expireTimeout(U32 ticks) {
    FW_ASSERT(this->m_flow == FlowState::OUT, static_cast<FwAssertArgType>(this->m_flow));
    const FwIndexType pacer = this->m_pacer;
    FW_ASSERT((pacer >= 0) && (pacer < NUM_OUTPUTS), static_cast<FwAssertArgType>(pacer));
    this->log_WARNING_HI_StatusTimeout(pacer, ticks);
    this->m_states[pacer] = ComFlowSplitter_OutputState::TIMED_OUT;
    // FAILURE goes before completeFrame(), which may send the recovery SUCCESS
    Fw::Success failure = Fw::Success::FAILURE;
    this->comStatusOut_out(0, failure);
    this->completeFrame(Fw::Success::FAILURE, ComFlowSplitter_ModeChangeTrigger::STATUS_TIMEOUT);
}

void ComFlowSplitter ::unexpectedStatus(FwIndexType outputNum, Fw::Success::T status) {
    FW_ASSERT((outputNum >= 0) && (outputNum < NUM_OUTPUTS), static_cast<FwAssertArgType>(outputNum));
    this->m_unexpectedStatuses[outputNum]++;
    this->log_WARNING_LO_UnexpectedStatus(outputNum, status, this->m_states[outputNum]);
}

void ComFlowSplitter ::resetTimeoutUnlessCounting() {
    if (!this->timeoutCounting()) {
        this->m_timeoutTicks = 0;
    }
}

void ComFlowSplitter ::checkReturnOverdue(U32 timeoutTicks) {
    if ((this->m_flow != FlowState::OUT) || this->m_pacerReturned || (timeoutTicks == 0)) {
        this->m_returnTicks = 0;
        return;
    }
    if (this->m_returnTicks < std::numeric_limits<U32>::max()) {
        this->m_returnTicks++;
    }
    if ((this->m_returnTicks >= timeoutTicks) && !this->m_returnOverdue) {
        this->m_returnOverdue = true;
        this->log_WARNING_HI_ReturnOverdue(this->m_pacer, timeoutTicks);
    }
}

void ComFlowSplitter ::writeTelemetry() {
    FW_ASSERT(this->m_configured);
    ComFlowSplitter_OutputStates states;
    ComFlowSplitter_OutputCounts framesSent;
    ComFlowSplitter_OutputCounts framesDropped;
    ComFlowSplitter_OutputCounts flushesIgnored;
    ComFlowSplitter_OutputCounts unexpectedStatuses;
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        const FwSizeType index = static_cast<FwSizeType>(i);
        states[index] = this->m_states[i];
        framesSent[index] = this->m_framesSent[i];
        framesDropped[index] = this->m_framesDropped[i];
        flushesIgnored[index] = this->m_flushesIgnored[i];
        unexpectedStatuses[index] = this->m_unexpectedStatuses[i];
    }
    this->tlmWrite_Mode(this->m_mode);
    this->tlmWrite_States(states);
    this->tlmWrite_FramesSent(framesSent);
    this->tlmWrite_FramesDropped(framesDropped);
    this->tlmWrite_FlushesIgnored(flushesIgnored);
    this->tlmWrite_UnexpectedStatuses(unexpectedStatuses);
    this->tlmWrite_StatusesDropped(this->m_statusesDropped.load());
}

}  // namespace Svc
