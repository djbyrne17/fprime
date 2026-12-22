// ======================================================================
// \title  ComFlowSplitterTester.cpp
// \author djbyrne
// \brief  cpp file for ComFlowSplitter component test harness implementation class
// ======================================================================

#include "ComFlowSplitterTester.hpp"

#include <cstring>
#include <limits>

#include "STest/Pick/Pick.hpp"

namespace Svc {

using Mode = ComFlowSplitterCfg::ComFlowMode;
using Role = ComFlowSplitter_OutputRole;
using State = ComFlowSplitter_OutputState;
using Trigger = ComFlowSplitter_ModeChangeTrigger;
using Up = ComFlowSplitterTester::UpstreamCall;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

ComFlowSplitterTester ::ComFlowSplitterTester(OutputKind kind)
    : ComFlowSplitterGTestBase("ComFlowSplitterTester", ComFlowSplitterTester::MAX_HISTORY_SIZE),
      component("ComFlowSplitter"),
      m_kind(kind),
      m_table(testTable()) {
    this->initComponents();
    this->connectPorts();
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        this->m_adapters[i].kind = kind;
    }
}

ComFlowSplitterTester ::ComFlowSplitterTester(OutputKind kind, const Unconnected& unconnected, FwSizeType queueDepth)
    : ComFlowSplitterGTestBase("ComFlowSplitterTester", ComFlowSplitterTester::MAX_HISTORY_SIZE),
      component("ComFlowSplitter"),
      m_kind(kind),
      m_unconnected(unconnected),
      m_table(testTable()) {
    this->init();
    this->component.init(queueDepth, ComFlowSplitterTester::TEST_INSTANCE_ID);
    this->connectPortsExcept(unconnected);
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        this->m_adapters[i].kind = kind;
        this->m_adapters[i].connected = !unconnected.outDataOut[i];
    }
}

ComFlowSplitterTester ::~ComFlowSplitterTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void ComFlowSplitterTester ::configureStoresTable(Mode::T initialMode) {
    this->setUp(initialMode);
    this->sendFrame();
    this->assertGotOriginal(pacerOf(initialMode));
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        const Role::T role = roleOf(initialMode, i);
        if (role == Role::BEST_EFFORT) {
            this->assertGotCopy(i);
        } else if (role == Role::OFF) {
            EXPECT_EQ(this->received(i), 0U) << "OFF output " << i;
        }
    }
    this->clearHistory();
    this->tick();
    ASSERT_TLM_Mode(0, initialMode);
}

void ComFlowSplitterTester ::configureAssertsPacingCount() {
    // A row with no PACING output
    ComFlowSplitter_ModeTable none = testTable();
    none[2][2] = Role::OFF;
    ASSERT_DEATH_IF_SUPPORTED(this->component.configure(none, Mode::MODE_0), assertPattern().toChar());
    // A row with two PACING outputs
    ComFlowSplitter_ModeTable two = testTable();
    two[3][3] = Role::PACING;
    ASSERT_DEATH_IF_SUPPORTED(this->component.configure(two, Mode::MODE_0), assertPattern().toChar());
    // The test table itself is accepted
    this->configure(Mode::MODE_0);
}

void ComFlowSplitterTester ::configureAssertsInitialMode() {
    Mode undefined;
    // A run-time value: GCC rejects a constant conversion to an enum value out of its range
    const U32 invalid = STest::Pick::lowerUpper(Mode::NUM_CONSTANTS, Mode::NUM_CONSTANTS);
    undefined.e = static_cast<Mode::T>(invalid);
    ASSERT_DEATH_IF_SUPPORTED(this->component.configure(testTable(), undefined), assertPattern().toChar());
}

void ComFlowSplitterTester ::assertConfigureDies(const Unconnected& unconnected) {
    ComFlowSplitterTester tester(OutputKind::SYNC, unconnected, TEST_INSTANCE_QUEUE_DEPTH);
    ASSERT_DEATH_IF_SUPPORTED(tester.configure(Mode::MODE_0), assertPattern().toChar());
}

void ComFlowSplitterTester ::configureAssertsPorts() {
    // Each port of SDD Table 4, unconnected alone
    {
        Unconnected u;
        u.dataReturnOut = true;
        assertConfigureDies(u);
    }
    {
        Unconnected u;
        u.comStatusOut = true;
        assertConfigureDies(u);
    }
    {
        Unconnected u;
        u.bufferDeallocate = true;
        assertConfigureDies(u);
    }
    // The PACING output of the initial mode, and of a mode that is not the initial mode
    {
        Unconnected u;
        u.outDataOut[0] = true;
        assertConfigureDies(u);
    }
    {
        Unconnected u;
        u.outDataOut[2] = true;
        assertConfigureDies(u);
    }
    // No copies at all: both buffer ports unconnected is accepted
    {
        Unconnected u;
        u.bufferAllocate = true;
        u.bufferDeallocate = true;
        ComFlowSplitterTester tester(OutputKind::SYNC, u, TEST_INSTANCE_QUEUE_DEPTH);
        tester.configure(Mode::MODE_0);
    }
}

void ComFlowSplitterTester ::unconnectedBestEffort() {
    // Constructed with outDataOut[3] unconnected: output 3 is BEST_EFFORT in MODE_0. Its adapter
    // still reports SUCCESS, so only its absence keeps it from getting copies
    this->setUp(Mode::MODE_0);
    this->invokeStatus(3, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->clearHistory();
    this->sendFrame();
    this->assertGotOriginal(0);
    this->assertGotCopy(1);
    ASSERT_EVENTS_FrameDropped_SIZE(0);
    ASSERT_EVENTS_CopyAllocationFailed_SIZE(0);
    ASSERT_from_bufferAllocate_SIZE(1);
    this->finish(0);
    this->finish(1);
    this->clearHistory();
    this->tick();
    ASSERT_TLM_FramesDropped(0, ComFlowSplitter_OutputCounts({0, 0, 0, 1}));
    ASSERT_TLM_States(0, ComFlowSplitter_OutputStates({State::READY, State::READY, State::READY, State::NOT_READY}));
}

void ComFlowSplitterTester ::optionalPortsUnconnected() {
    // Constructed with flushOut and pingOut unconnected
    this->setUp(Mode::MODE_0);
    this->clearHistory();
    this->invoke_to_flushIn(0, 0);
    this->dispatchAll();
    this->invoke_to_pingIn(0, 0x1234ABCD);
    this->dispatchAll();
    // The ports are not connected to the tester, so the proof is that nothing asserted, and that
    // the PACING flush is counted as ignored
    this->tick();
    ASSERT_TLM_FlushesIgnored(0, ComFlowSplitter_OutputCounts({1, 0, 0, 0}));
}

void ComFlowSplitterTester ::configureOnce() {
    ComCfg::FrameContext context;
    Fw::Buffer frame(this->m_frameData, 8);
    Fw::Success success = Fw::Success::SUCCESS;
    // Every input before configure(). For dataIn and outDataReturnIn, set the state in which no
    // other assert of the handler fires, so that only the configure() check can stop it (a copy
    // that is not from the pool would fail the test at its deallocation instead of asserting)
    this->component.m_upstreamWaiting = false;
    this->component.m_awaitReturn[1] = true;
    this->component.m_copies[1] = Fw::Buffer(this->m_frameData, 8);
    ASSERT_DEATH_IF_SUPPORTED(this->dataInAndDispatch(frame, context), assertPattern().toChar());
    ASSERT_DEATH_IF_SUPPORTED(this->returnAndDispatch(1, frame, context), assertPattern().toChar());
    ASSERT_DEATH_IF_SUPPORTED(this->statusAndDispatch(1, success), assertPattern().toChar());
    ASSERT_DEATH_IF_SUPPORTED(this->pingAndDispatch(1), assertPattern().toChar());
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_flushIn(1, 0), assertPattern().toChar());
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_schedIn(0, 0), assertPattern().toChar());
    ASSERT_DEATH_IF_SUPPORTED(this->sendCmd_SET_MODE(0, 0, Mode::MODE_1), assertPattern().toChar());
    this->component.m_upstreamWaiting = true;
    this->component.m_awaitReturn[1] = false;
    this->component.m_copies[1] = Fw::Buffer();
    // A second configure()
    this->configure(Mode::MODE_0);
    ASSERT_DEATH_IF_SUPPORTED(this->component.configure(testTable(), Mode::MODE_1), assertPattern().toChar());
}

void ComFlowSplitterTester ::configureAssertsQueueDepth() {
    {
        ComFlowSplitterTester tester(OutputKind::SYNC, Unconnected(), TEST_INSTANCE_QUEUE_DEPTH - 1);
        ASSERT_DEATH_IF_SUPPORTED(tester.configure(Mode::MODE_0), assertPattern().toChar());
    }
    {
        ComFlowSplitterTester tester(OutputKind::SYNC, Unconnected(), TEST_INSTANCE_QUEUE_DEPTH);
        tester.configure(Mode::MODE_0);
    }
}

void ComFlowSplitterTester ::startupSuccess() {
    this->configure(Mode::MODE_0);
    this->tick();
    ASSERT_TLM_States(
        0, ComFlowSplitter_OutputStates({State::NOT_READY, State::NOT_READY, State::NOT_READY, State::NOT_READY}));
    // BEST_EFFORT and OFF outputs start: nothing goes upstream
    this->invokeStatus(1, Fw::Success::SUCCESS);
    this->invokeStatus(2, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->assertNoUpstream();
    // The PACING output starts: one SUCCESS goes upstream
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->dispatchAll();
    const Up once[] = {Up::SUCCESS};
    this->assertUpstream(once);
    // A later start-up of a BEST_EFFORT output sends nothing more
    this->invokeStatus(3, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->assertUpstream(once);
}

void ComFlowSplitterTester ::nominalFrame() {
    this->setUp(Mode::MODE_0);
    this->clearUpstream();
    this->clearHistory();
    this->sendFrame();
    this->assertGotOriginal(0);
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        this->finish(i);
    }
    const Up expected[] = {Up::RETURN, Up::SUCCESS};
    this->assertUpstream(expected);
    ASSERT_from_dataReturnOut_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getData(), this->m_frameData);
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getSize(), this->m_frame.getSize());
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).context, this->m_frameContext);
    ASSERT_from_comStatusOut(0, Fw::Success::SUCCESS);
}

void ComFlowSplitterTester ::holdUntilPacingReady() {
    this->configure(Mode::MODE_0);
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->invokeStatus(3, Fw::Success::SUCCESS);
    this->dispatchAll();
    // MODE_2: PACING output 2 is not ready
    this->setMode(Mode::MODE_2);
    this->clearHistory();
    this->sendFrame();
    ASSERT_from_outDataOut_SIZE(0);
    ASSERT_from_bufferAllocate_SIZE(0);
    // Output 2 starts: the frame goes out, with the copy to output 3
    this->invokeStatus(2, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->assertGotOriginal(2);
    this->assertGotCopy(3);
    EXPECT_EQ(this->received(0), 0U);
}

void ComFlowSplitterTester ::copiesToReadyBestEffort() {
    this->setUp(Mode::MODE_0);
    // The BEST_EFFORT outputs keep their copies until the test finishes them
    this->setKind(1, OutputKind::ASYNC);
    this->setKind(3, OutputKind::ASYNC);
    this->clearHistory();
    this->sendFrame();
    this->assertGotOriginal(0);
    this->assertGotCopy(1);
    this->assertGotCopy(3);
    EXPECT_EQ(this->received(2), 0U);
    // One allocation of the frame size for each copy, each in its own buffer
    ASSERT_from_bufferAllocate_SIZE(2);
    ASSERT_from_bufferAllocate(0, this->m_frame.getSize());
    ASSERT_from_bufferAllocate(1, this->m_frame.getSize());
    EXPECT_NE(this->m_adapters[1].buffer.getData(), this->m_adapters[3].buffer.getData());
    EXPECT_EQ(this->poolInUse(), 2);
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        this->finish(i);
    }
    // Each returned copy is deallocated
    ASSERT_from_bufferDeallocate_SIZE(2);
    EXPECT_EQ(this->poolInUse(), 0);
}

void ComFlowSplitterTester ::copiesFilledBeforePacingSend() {
    this->setUp(Mode::MODE_0);
    this->m_adapters[0].mutateOnSend = true;
    this->sendFrame();
    this->assertGotOriginal(0);
    // The PACING output changed its bytes in the send; the copies still have the input bytes
    EXPECT_NE(this->m_frameData[0], this->m_frameSnapshot[0]);
    this->assertGotCopy(1);
    this->assertGotCopy(3);
}

void ComFlowSplitterTester ::offAndNotReadyGetNothing() {
    this->configure(Mode::MODE_0);
    this->setKind(0, this->holdingKind());
    this->setKind(1, OutputKind::ASYNC);
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->invokeStatus(1, Fw::Success::SUCCESS);
    this->invokeStatus(2, Fw::Success::SUCCESS);
    this->dispatchAll();
    // OFF output 2 is READY and NOT_READY output 3 never started: neither gets the frame
    this->clearHistory();
    this->sendFrame();
    this->assertGotOriginal(0);
    this->assertGotCopy(1);
    EXPECT_EQ(this->received(2), 0U);
    EXPECT_EQ(this->received(3), 0U);
    ASSERT_EVENTS_FrameDropped_SIZE(1);
    ASSERT_EVENTS_FrameDropped(0, 3, State::NOT_READY);
    this->finish(0);
    // Output 1 is BUSY with its copy: it gets nothing
    this->clearHistory();
    this->component.log_WARNING_LO_FrameDropped_ThrottleClear();
    this->sendFrame();
    EXPECT_EQ(this->received(1), 1U);
    ASSERT_EVENTS_FrameDropped_SIZE(2);
    ASSERT_EVENTS_FrameDropped(0, 1, State::BUSY);
    this->finish(1);
    // Output 0 times out: it becomes TIMED_OUT, and MODE_1 makes it BEST_EFFORT
    this->setTimeout(1);
    if (this->m_adapters[0].owesReturn) {
        this->invokeReturn(0);
        this->dispatchAll();
    }
    this->setMode(Mode::MODE_1);
    this->tick();
    ASSERT_EQ(this->stateOf(0), State::TIMED_OUT);
    this->clearHistory();
    this->component.log_WARNING_LO_FrameDropped_ThrottleClear();
    this->sendFrame();
    this->assertGotOriginal(1);
    this->assertGotCopy(2);
    EXPECT_EQ(this->received(0), 2U);
    ASSERT_EVENTS_FrameDropped_SIZE(1);
    ASSERT_EVENTS_FrameDropped(0, 0, State::TIMED_OUT);
}

void ComFlowSplitterTester ::bestEffortDropsCounted() {
    this->configure(Mode::MODE_0);
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->clearHistory();
    this->sendFrame();
    ASSERT_EVENTS_FrameDropped_SIZE(2);
    ASSERT_EVENTS_FrameDropped(0, 1, State::NOT_READY);
    ASSERT_EVENTS_FrameDropped(1, 3, State::NOT_READY);
    ASSERT_from_bufferAllocate_SIZE(0);
    this->finish(0);
    this->clearHistory();
    this->tick();
    ASSERT_TLM_FramesDropped(0, ComFlowSplitter_OutputCounts({0, 1, 0, 1}));
    ASSERT_TLM_FramesSent(0, ComFlowSplitter_OutputCounts({1, 0, 0, 0}));
    // The throttle (2) is reached: later drops are counted with no event, until it is cleared
    this->clearHistory();
    this->sendFrame();
    this->finish(0);
    ASSERT_EVENTS_FrameDropped_SIZE(0);
    this->component.log_WARNING_LO_FrameDropped_ThrottleClear();
    this->sendFrame();
    this->finish(0);
    ASSERT_EVENTS_FrameDropped_SIZE(2);
    this->clearHistory();
    this->tick();
    ASSERT_TLM_FramesDropped(0, ComFlowSplitter_OutputCounts({0, 3, 0, 3}));
    // The throttle reopens 300 s after its first event, and not before
    this->component.log_WARNING_LO_FrameDropped_ThrottleClear();
    this->setTestTime(Fw::Time(1000, 0));
    this->clearHistory();
    this->sendFrame();
    this->finish(0);
    ASSERT_EVENTS_FrameDropped_SIZE(2);
    this->setTestTime(Fw::Time(1299, 999999));
    this->sendFrame();
    this->finish(0);
    ASSERT_EVENTS_FrameDropped_SIZE(2);
    this->setTestTime(Fw::Time(1300, 0));
    this->sendFrame();
    this->finish(0);
    ASSERT_EVENTS_FrameDropped_SIZE(4);
}

void ComFlowSplitterTester ::copyAllocationFails() {
    this->setUp(Mode::MODE_0);
    const PoolMode modes[] = {PoolMode::NULL_BUFFER, PoolMode::SHORT, PoolMode::EMPTY};
    U32 drops = 0;
    for (const PoolMode mode : modes) {
        this->m_poolMode = mode;
        this->clearHistory();
        this->sendFrame();
        this->assertGotOriginal(0);
        EXPECT_EQ(this->received(1), drops);
        EXPECT_EQ(this->received(3), drops);
        ASSERT_EVENTS_CopyAllocationFailed_SIZE(2);
        ASSERT_EVENTS_CopyAllocationFailed(0, 1, this->m_frame.getSize());
        ASSERT_EVENTS_CopyAllocationFailed(1, 3, this->m_frame.getSize());
        ASSERT_EVENTS_FrameDropped_SIZE(0);
        // A short or empty but real allocation is returned at once
        ASSERT_from_bufferDeallocate_SIZE((mode == PoolMode::NULL_BUFFER) ? 0U : 2U);
        EXPECT_EQ(this->poolInUse(), 0);
        this->finish(0);
        // Clear the throttle so that each pool mode reports
        this->component.log_WARNING_LO_CopyAllocationFailed_ThrottleClear();
    }
    this->clearHistory();
    this->tick();
    ASSERT_TLM_FramesDropped(0, ComFlowSplitter_OutputCounts({0, 3, 0, 3}));
    // Without a clear, the throttle (5) stops the event after 5 of 6 failures
    this->m_poolMode = PoolMode::NULL_BUFFER;
    this->clearHistory();
    for (U32 frame = 0; frame < 3; frame++) {
        this->sendFrame();
        this->finish(0);
    }
    ASSERT_EVENTS_CopyAllocationFailed_SIZE(5);
    this->clearHistory();
    this->tick();
    ASSERT_TLM_FramesDropped(0, ComFlowSplitter_OutputCounts({0, 6, 0, 6}));
    // The throttle reopens 60 s after its first event, and not before
    this->component.log_WARNING_LO_CopyAllocationFailed_ThrottleClear();
    this->setTestTime(Fw::Time(1000, 0));
    this->clearHistory();
    for (U32 frame = 0; frame < 3; frame++) {
        this->sendFrame();
        this->finish(0);
    }
    ASSERT_EVENTS_CopyAllocationFailed_SIZE(5);
    this->setTestTime(Fw::Time(1059, 999999));
    this->sendFrame();
    this->finish(0);
    ASSERT_EVENTS_CopyAllocationFailed_SIZE(5);
    this->setTestTime(Fw::Time(1060, 0));
    this->sendFrame();
    this->finish(0);
    ASSERT_EVENTS_CopyAllocationFailed_SIZE(7);
    // The pool recovers: copies go out again
    this->m_poolMode = PoolMode::NORMAL;
    this->sendFrame();
    this->assertGotCopy(1);
    this->assertGotCopy(3);
}

void ComFlowSplitterTester ::noAllocatorNoCopies() {
    // Constructed with bufferAllocate and bufferDeallocate unconnected
    this->setUp(Mode::MODE_0);
    this->clearHistory();
    this->sendFrame();
    this->assertGotOriginal(0);
    EXPECT_EQ(this->received(1), 0U);
    EXPECT_EQ(this->received(3), 0U);
    ASSERT_EVENTS_SIZE(0);
    this->finish(0);
    this->tick();
    ASSERT_TLM_FramesDropped(0, ComFlowSplitter_OutputCounts({0, 1, 0, 1}));
}

void ComFlowSplitterTester ::slowBestEffortNoStall() {
    this->setUp(Mode::MODE_0);
    this->setKind(1, OutputKind::ASYNC);
    // Output 1 takes a copy of the first frame and never answers
    for (U32 frame = 0; frame < 3; frame++) {
        this->clearUpstream();
        this->clearHistory();
        this->sendFrame();
        this->assertGotOriginal(0);
        this->finish(0);
        this->finish(3);
        const Up expected[] = {Up::RETURN, Up::SUCCESS};
        this->assertUpstream(expected);
    }
    EXPECT_EQ(this->received(1), 1U);
    EXPECT_EQ(this->received(3), 3U);
}

void ComFlowSplitterTester ::returnDuringSend() {
    this->setUp(Mode::MODE_0);
    // Synchronous adapters return and send their status inside the send
    this->setKind(0, OutputKind::SYNC);
    this->setKind(1, OutputKind::SYNC);
    this->clearUpstream();
    this->clearHistory();
    this->invokeFrame();
    // Before the send nothing is queued but the frame; dispatching sends the frame and the copies
    // even though the PACING output already answered inside its send
    this->dispatchAll();
    this->assertGotOriginal(0);
    this->assertGotCopy(1);
    this->finish(3);
    const Up expected[] = {Up::RETURN, Up::SUCCESS};
    this->assertUpstream(expected);
    EXPECT_EQ(this->stateOf(0), State::READY);
    EXPECT_EQ(this->stateOf(1), State::READY);
    EXPECT_EQ(this->poolInUse(), 0);
}

void ComFlowSplitterTester ::statusBeforeReturn() {
    this->setUp(Mode::MODE_0);
    this->setKind(0, OutputKind::ASYNC);
    this->setKind(1, OutputKind::ASYNC);
    this->clearUpstream();
    this->sendFrame();
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->assertNoUpstream();
    EXPECT_EQ(this->stateOf(0), State::BUSY);
    this->invokeReturn(0);
    this->dispatchAll();
    const Up expected[] = {Up::RETURN, Up::SUCCESS};
    this->assertUpstream(expected);
    EXPECT_EQ(this->stateOf(0), State::READY);
    // An early FAILURE is held too: the PACING output goes NOT_READY and FAILURE goes upstream
    // after the return; a BEST_EFFORT output goes NOT_READY and nothing goes upstream
    this->finish(1);
    this->finish(3);
    this->clearUpstream();
    this->sendFrame();
    this->invokeStatus(0, Fw::Success::FAILURE);
    this->invokeStatus(1, Fw::Success::FAILURE);
    this->dispatchAll();
    this->assertNoUpstream();
    this->invokeReturn(1);
    this->dispatchAll();
    this->assertNoUpstream();
    EXPECT_EQ(this->stateOf(1), State::NOT_READY);
    this->invokeReturn(0);
    this->dispatchAll();
    const Up failed[] = {Up::RETURN, Up::FAILURE};
    this->assertUpstream(failed);
    EXPECT_EQ(this->stateOf(0), State::NOT_READY);
}

void ComFlowSplitterTester ::pacingFailureAndRecovery() {
    this->setUp(Mode::MODE_0);
    this->clearUpstream();
    this->setNextStatus(0, Fw::Success::FAILURE);
    this->sendFrame();
    this->finish(0, Fw::Success::FAILURE);
    const Up failed[] = {Up::RETURN, Up::FAILURE};
    this->assertUpstream(failed);
    EXPECT_EQ(this->stateOf(0), State::NOT_READY);
    // Recovery: one SUCCESS goes upstream
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->dispatchAll();
    const Up recovered[] = {Up::RETURN, Up::FAILURE, Up::SUCCESS};
    this->assertUpstream(recovered);
    // A second SUCCESS with nothing out is unexpected and goes nowhere
    this->clearHistory();
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->assertUpstream(recovered);
    ASSERT_EVENTS_UnexpectedStatus_SIZE(1);
    ASSERT_EVENTS_UnexpectedStatus(0, 0, Fw::Success::SUCCESS, State::READY);
}

void ComFlowSplitterTester ::bestEffortFailureStaysLocal() {
    this->setUp(Mode::MODE_0);
    this->clearUpstream();
    this->setNextStatus(1, Fw::Success::FAILURE);
    this->sendFrame();
    this->finish(1, Fw::Success::FAILURE);
    this->finish(3);
    this->finish(0);
    const Up expected[] = {Up::RETURN, Up::SUCCESS};
    this->assertUpstream(expected);
    EXPECT_EQ(this->stateOf(1), State::NOT_READY);
    // Output 1 gets nothing until it recovers; its recovery goes nowhere upstream
    this->sendFrame();
    EXPECT_EQ(this->received(1), 1U);
    this->finish(0);
    this->finish(3);
    this->clearUpstream();
    this->invokeStatus(1, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->assertNoUpstream();
    EXPECT_EQ(this->stateOf(1), State::READY);
    this->sendFrame();
    this->assertGotCopy(1);
}

void ComFlowSplitterTester ::statesTelemetry() {
    this->configure(Mode::MODE_0);
    this->setKind(0, OutputKind::ASYNC);
    this->setKind(1, OutputKind::ASYNC);
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->invokeStatus(1, Fw::Success::SUCCESS);
    // Output 2 is OFF in MODE_0: its state is kept and shown
    this->invokeStatus(2, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->clearHistory();
    this->tick();
    ASSERT_TLM_States(0, ComFlowSplitter_OutputStates({State::READY, State::READY, State::READY, State::NOT_READY}));
    this->sendFrame();
    this->clearHistory();
    this->tick();
    ASSERT_TLM_States(0, ComFlowSplitter_OutputStates({State::BUSY, State::BUSY, State::READY, State::NOT_READY}));
}

void ComFlowSplitterTester ::unexpectedStatus() {
    this->configure(Mode::MODE_0);
    this->setKind(1, OutputKind::ASYNC);
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->invokeStatus(1, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->clearHistory();
    this->clearUpstream();
    // READY output: a status with nothing out
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->dispatchAll();
    ASSERT_EVENTS_UnexpectedStatus_SIZE(1);
    ASSERT_EVENTS_UnexpectedStatus(0, 0, Fw::Success::SUCCESS, State::READY);
    EXPECT_EQ(this->stateOf(0), State::READY);
    // NOT_READY output: a FAILURE
    this->invokeStatus(3, Fw::Success::FAILURE);
    this->dispatchAll();
    ASSERT_EVENTS_UnexpectedStatus(1, 3, Fw::Success::FAILURE, State::NOT_READY);
    EXPECT_EQ(this->stateOf(3), State::NOT_READY);
    // BUSY output: a second status for one copy
    this->sendFrame();
    this->invokeStatus(1, Fw::Success::SUCCESS);
    this->dispatchAll();
    Fw::Success failure = Fw::Success::FAILURE;
    this->invoke_to_outComStatusIn(1, failure);
    this->dispatchAll();
    ASSERT_EVENTS_UnexpectedStatus_SIZE(3);
    ASSERT_EVENTS_UnexpectedStatus(2, 1, Fw::Success::FAILURE, State::BUSY);
    // The held SUCCESS, not the unexpected FAILURE, applies at the return
    this->invokeReturn(1);
    this->dispatchAll();
    EXPECT_EQ(this->stateOf(1), State::READY);
    this->tick();
    ASSERT_TLM_UnexpectedStatuses(0, ComFlowSplitter_OutputCounts({1, 1, 0, 1}));
    // Three more: the throttle (5) passes two, and every status is counted
    this->clearHistory();
    for (U32 n = 0; n < 3; n++) {
        this->invokeStatus(0, Fw::Success::SUCCESS);
        this->dispatchAll();
    }
    ASSERT_EVENTS_UnexpectedStatus_SIZE(2);
    this->tick();
    ASSERT_TLM_UnexpectedStatuses(0, ComFlowSplitter_OutputCounts({4, 1, 0, 1}));
}

void ComFlowSplitterTester ::statusFromUnconnectedOutput() {
    // Constructed with outDataOut[3] unconnected
    this->setUp(Mode::MODE_0);
    this->clearHistory();
    this->invokeStatus(3, Fw::Success::SUCCESS);
    this->dispatchAll();
    ASSERT_EVENTS_UnexpectedStatus_SIZE(1);
    ASSERT_EVENTS_UnexpectedStatus(0, 3, Fw::Success::SUCCESS, State::NOT_READY);
    EXPECT_EQ(this->stateOf(3), State::NOT_READY);
    this->tick();
    ASSERT_TLM_UnexpectedStatuses(0, ComFlowSplitter_OutputCounts({0, 0, 0, 1}));
}

void ComFlowSplitterTester ::returnWithNothingOutAsserts() {
    this->setUp(Mode::MODE_0);
    Fw::Buffer stray(this->m_frameData, 4);
    ComCfg::FrameContext context;
    ASSERT_DEATH_IF_SUPPORTED(this->returnAndDispatch(1, stray, context), assertPattern().toChar());
    // A second return of the frame out, while the PACING output still owes its status: only the
    // return check catches it, since the frame is still out
    this->setKind(0, OutputKind::RETURN_NOW);
    this->sendFrame();
    Adapter& pacer = this->m_adapters[0];
    ASSERT_FALSE(pacer.owesReturn);
    ASSERT_TRUE(pacer.owesStatus);
    ASSERT_DEATH_IF_SUPPORTED(this->returnAndDispatch(0, pacer.buffer, pacer.context), assertPattern().toChar());
}

void ComFlowSplitterTester ::secondFrameAsserts() {
    this->configure(Mode::MODE_0);
    const FwIndexType started[] = {0, 1, 3};
    for (const FwIndexType i : started) {
        this->invokeStatus(i, Fw::Success::SUCCESS);
    }
    this->dispatchAll();
    // A frame held: PACING output 2 of MODE_2 never started
    this->setMode(Mode::MODE_2);
    this->sendFrame();
    ASSERT_EQ(this->received(2), 0U);
    ASSERT_DEATH_IF_SUPPORTED(this->dataInAndDispatch(this->m_frame, this->m_frameContext), assertPattern().toChar());
    // A frame out: output 2 starts and keeps the frame
    this->setKind(2, this->holdingKind());
    this->setKind(3, OutputKind::ASYNC);
    this->invokeStatus(2, Fw::Success::SUCCESS);
    this->dispatchAll();
    this->assertGotOriginal(2);
    ASSERT_DEATH_IF_SUPPORTED(this->dataInAndDispatch(this->m_frame, this->m_frameContext), assertPattern().toChar());
}

void ComFlowSplitterTester ::badFrameAsserts() {
    this->configure(Mode::MODE_0);
    ComCfg::FrameContext context;
    Fw::Buffer frame(this->m_frameData, 8);
    // Before the start-up SUCCESS
    ASSERT_DEATH_IF_SUPPORTED(this->dataInAndDispatch(frame, context), assertPattern().toChar());
    this->startAll();
    // An invalid buffer: null, and empty
    Fw::Buffer null;
    ASSERT_DEATH_IF_SUPPORTED(this->dataInAndDispatch(null, context), assertPattern().toChar());
    Fw::Buffer empty(this->m_frameData, 0);
    ASSERT_DEATH_IF_SUPPORTED(this->dataInAndDispatch(empty, context), assertPattern().toChar());
    // After a FAILURE, before the recovery SUCCESS
    this->setNextStatus(0, Fw::Success::FAILURE);
    this->sendFrame();
    this->finish(0, Fw::Success::FAILURE);
    ASSERT_DEATH_IF_SUPPORTED(this->dataInAndDispatch(frame, context), assertPattern().toChar());
}

void ComFlowSplitterTester ::statusQueueOverflow() {
    const U32 maxQueued = ComFlowSplitter::MAX_QUEUED_STATUSES;
    this->configure(Mode::MODE_0);
    // A burst from output 3: only MAX_QUEUED_STATUSES are queued, the rest are dropped
    const U32 burst = 2 * static_cast<U32>(TEST_INSTANCE_QUEUE_DEPTH);
    for (U32 i = 0; i < burst; i++) {
        this->invokeStatus(3, Fw::Success::FAILURE);
    }
    ASSERT_EQ(this->component.m_queue.getMessagesAvailable(), static_cast<FwSizeType>(maxQueued));
    // Output 0 still has its own slots: its start-up SUCCESS goes through
    this->invokeStatus(0, Fw::Success::SUCCESS);
    this->dispatchAll();
    EXPECT_EQ(this->stateOf(0), State::READY);
    const Up started[] = {Up::SUCCESS};
    this->assertUpstream(started);
    this->clearHistory();
    this->tick();
    ASSERT_TLM_StatusesDropped(0, burst - maxQueued);
    ASSERT_TLM_UnexpectedStatuses(0, ComFlowSplitter_OutputCounts({0, 0, 0, maxQueued}));
    // The count of queued statuses returns to 0: the next burst queues MAX_QUEUED_STATUSES again
    for (U32 i = 0; i < burst; i++) {
        this->invokeStatus(3, Fw::Success::FAILURE);
    }
    ASSERT_EQ(this->component.m_queue.getMessagesAvailable(), static_cast<FwSizeType>(maxQueued));
    this->dispatchAll();
    this->clearHistory();
    this->tick();
    ASSERT_TLM_StatusesDropped(0, 2 * (burst - maxQueued));
}

void ComFlowSplitterTester ::fullQueueNoAssert() {
    const U32 maxQueued = ComFlowSplitter::MAX_QUEUED_STATUSES;
    const FwSizeType depth = TEST_INSTANCE_QUEUE_DEPTH;
    const FwIndexType last = NUM_OUTPUTS - 1;
    this->setUp(Mode::MODE_0);
    // Statuses beyond the protocol from every output but the last, as with the thread stalled:
    // each output queues maxQueued and the rest are dropped. Pings fill the queue
    for (FwIndexType i = 0; i < last; i++) {
        for (U32 n = 0; n < 2 * maxQueued; n++) {
            this->invokeStatus(i, Fw::Success::SUCCESS);
        }
    }
    const FwSizeType queued = this->component.m_queue.getMessagesAvailable();
    ASSERT_EQ(queued, static_cast<FwSizeType>(last) * maxQueued);
    for (FwSizeType n = queued; n < depth; n++) {
        this->invoke_to_pingIn(0, static_cast<U32>(n));
    }
    ASSERT_EQ(this->component.m_queue.getMessagesAvailable(), depth);
    this->clearHistory();
    // A full queue: no input asserts. Each internal hook clears its flag, SET_MODE fails, and the
    // last output's status is dropped by the statusInternal hook
    this->invoke_to_schedIn(0, 0);
    this->invoke_to_flushIn(0, 0);
    this->invokeStatus(last, Fw::Success::SUCCESS);
    EXPECT_EQ(this->component.m_statusesQueued[last], 0U);
    const U32 cmdSeq = this->m_cmdSeq++;
    this->sendCmd_SET_MODE(0, cmdSeq, Mode::MODE_1);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, ComFlowSplitterComponentBase::OPCODE_SET_MODE, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_FALSE(this->component.m_schedQueued);
    EXPECT_FALSE(this->component.m_flushQueued[0]);
    EXPECT_FALSE(this->component.m_setModeQueued);
    this->dispatchAll();
    // Nothing was lost but the dropped messages: the tick, the flush and the mode work again
    EXPECT_EQ(this->component.m_mode, Mode::MODE_0);
    this->clearHistory();
    this->invoke_to_flushIn(0, 0);
    this->dispatchAll();
    ASSERT_from_flushOut_SIZE(1);
    this->tick();
    ASSERT_TLM_StatusesDropped(0, static_cast<U32>(last) * maxQueued + 1U);
    this->setMode(Mode::MODE_1);
    EXPECT_EQ(this->component.m_mode, Mode::MODE_1);
}

void ComFlowSplitterTester ::modeOnlyByCommand() {
    this->setUp(Mode::MODE_0);
    for (U32 frame = 0; frame < 20; frame++) {
        this->clearHistory();
        const Fw::Success::T status = (frame % 3 == 0) ? Fw::Success::FAILURE : Fw::Success::SUCCESS;
        this->setNextStatus(0, status);
        this->sendFrame();
        for (FwIndexType i = 1; i < NUM_OUTPUTS; i++) {
            this->finish(i);
            this->invoke_to_flushIn(i, 0);
        }
        this->finish(0, status);
        if (status == Fw::Success::FAILURE) {
            this->invokeStatus(0, Fw::Success::SUCCESS);
        }
        this->invoke_to_flushIn(0, 0);
        this->dispatchAll();
        this->tick(3);
        ASSERT_EVENTS_ModeChanged_SIZE(0);
        EXPECT_EQ(this->component.m_mode, Mode::MODE_0);
    }
}

void ComFlowSplitterTester ::setModeIdle() {
    this->setUp(Mode::MODE_0);
    this->clearHistory();
    this->invokeSetMode(Mode::MODE_1);
    // The command completed before the mode took effect
    ASSERT_EVENTS_ModeChanged_SIZE(0);
    this->dispatchAll();
    ASSERT_EVENTS_ModeCommanded_SIZE(1);
    ASSERT_EVENTS_ModeCommanded(0, Mode::MODE_1);
    ASSERT_EVENTS_ModeChanged_SIZE(1);
    ASSERT_EVENTS_ModeChanged(0, Mode::MODE_0, Mode::MODE_1, Trigger::COMMAND);
    ASSERT_EVENTS_ModeChangePending_SIZE(0);
    this->sendFrame();
    this->assertGotOriginal(1);
    this->assertGotCopy(0);
    this->assertGotCopy(2);
    EXPECT_EQ(this->received(3), 0U);
}

void ComFlowSplitterTester ::setModeHolding() {
    this->configure(Mode::MODE_0);
    const FwIndexType started[] = {0, 1, 3};
    for (const FwIndexType i : started) {
        this->invokeStatus(i, Fw::Success::SUCCESS);
    }
    this->dispatchAll();
    this->setMode(Mode::MODE_2);
    this->sendFrame();
    ASSERT_EQ(this->received(3), 0U);
    // HOLDING: the mode applies at once and the held frame goes out under it
    this->clearHistory();
    this->setMode(Mode::MODE_0);
    ASSERT_EVENTS_ModeChanged_SIZE(1);
    ASSERT_EVENTS_ModeChanged(0, Mode::MODE_2, Mode::MODE_0, Trigger::COMMAND);
    this->assertGotOriginal(0);
    this->assertGotCopy(1);
    this->assertGotCopy(3);
}

void ComFlowSplitterTester ::setModeOut() {
    this->setUp(Mode::MODE_0);
    this->setKind(0, this->holdingKind());
    this->sendFrame();
    this->clearHistory();
    this->clearUpstream();
    this->setMode(Mode::MODE_1);
    ASSERT_EVENTS_ModeChangePending_SIZE(1);
    ASSERT_EVENTS_ModeChangePending(0, Mode::MODE_1);
    ASSERT_EVENTS_ModeChanged_SIZE(0);
    EXPECT_EQ(this->component.m_mode, Mode::MODE_0);
    this->finish(1);
    this->finish(3);
    ASSERT_EVENTS_ModeChanged_SIZE(0);
    this->finish(0);
    ASSERT_EVENTS_ModeChanged_SIZE(1);
    ASSERT_EVENTS_ModeChanged(0, Mode::MODE_0, Mode::MODE_1, Trigger::FRAME_COMPLETE);
    this->sendFrame();
    this->assertGotOriginal(1);
}

void ComFlowSplitterTester ::setModeReplaceAndCancel() {
    this->setUp(Mode::MODE_0);
    this->setKind(0, this->holdingKind());
    // Replace, then cancel
    this->sendFrame();
    this->clearHistory();
    this->setMode(Mode::MODE_1);
    this->setMode(Mode::MODE_2);
    ASSERT_EVENTS_ModeChangePending_SIZE(2);
    ASSERT_EVENTS_ModeChangePending(1, Mode::MODE_2);
    this->setMode(Mode::MODE_0);
    ASSERT_EVENTS_ModeChangeCanceled_SIZE(1);
    ASSERT_EVENTS_ModeChangeCanceled(0, Mode::MODE_2);
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        this->finish(i);
    }
    ASSERT_EVENTS_ModeChanged_SIZE(0);
    // The mode in effect with nothing pending: no event but ModeCommanded
    this->clearHistory();
    this->sendFrame();
    this->setMode(Mode::MODE_0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ModeCommanded_SIZE(1);
    // Replace, then complete: the last mode applies
    this->setMode(Mode::MODE_1);
    this->setMode(Mode::MODE_2);
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        this->finish(i);
    }
    ASSERT_EVENTS_ModeChanged_SIZE(1);
    ASSERT_EVENTS_ModeChanged(0, Mode::MODE_0, Mode::MODE_2, Trigger::FRAME_COMPLETE);
}

void ComFlowSplitterTester ::setModeBurst() {
    this->setUp(Mode::MODE_0);
    this->clearHistory();
    this->invokeSetMode(Mode::MODE_1);
    this->invokeSetMode(Mode::MODE_2);
    this->invokeSetMode(Mode::MODE_3);
    ASSERT_CMD_RESPONSE_SIZE(3);
    ASSERT_EVENTS_ModeCommanded_SIZE(3);
    ASSERT_EVENTS_ModeCommanded(2, Mode::MODE_3);
    this->dispatchAll();
    ASSERT_EVENTS_ModeChanged_SIZE(1);
    ASSERT_EVENTS_ModeChanged(0, Mode::MODE_0, Mode::MODE_3, Trigger::COMMAND);
}

void ComFlowSplitterTester ::setModeUndefined() {
    this->setUp(Mode::MODE_0);
    this->clearHistory();
    Fw::CmdArgBuffer args;
    const Fw::SerializeStatus status = args.serializeFrom(static_cast<Mode::SerialType>(Mode::NUM_CONSTANTS));
    ASSERT_EQ(status, Fw::FW_SERIALIZE_OK);
    const FwOpcodeType opCode = static_cast<FwOpcodeType>(this->component.getIdBase()) +
                                static_cast<FwOpcodeType>(ComFlowSplitterComponentBase::OPCODE_SET_MODE);
    this->sendRawCmd(opCode, 7, args);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opCode, 7, Fw::CmdResponse::FORMAT_ERROR);
    ASSERT_EVENTS_SIZE(0);
    EXPECT_EQ(this->component.m_mode, Mode::MODE_0);
}

void ComFlowSplitterTester ::setModeWakesUpstream() {
    this->setUp(Mode::MODE_0);
    this->setNextStatus(0, Fw::Success::FAILURE);
    this->sendFrame();
    for (FwIndexType i = 1; i < NUM_OUTPUTS; i++) {
        this->finish(i);
    }
    this->finish(0, Fw::Success::FAILURE);
    this->clearUpstream();
    // Output 1 is READY: the new mode wakes the waiting upstream once
    this->setMode(Mode::MODE_1);
    const Up expected[] = {Up::SUCCESS};
    this->assertUpstream(expected);
    this->sendFrame();
    this->assertGotOriginal(1);
}

void ComFlowSplitterTester ::pacerBusyWithCopyAtModeChange() {
    this->setUp(Mode::MODE_0);
    this->setKind(1, OutputKind::ASYNC);
    this->setNextStatus(0, Fw::Success::FAILURE);
    this->sendFrame();
    this->finish(3);
    this->finish(0, Fw::Success::FAILURE);
    this->clearUpstream();
    // Output 1 is BUSY with its copy: no SUCCESS yet
    this->setMode(Mode::MODE_1);
    this->assertNoUpstream();
    this->finish(1);
    const Up expected[] = {Up::SUCCESS};
    this->assertUpstream(expected);
}

void ComFlowSplitterTester ::timeoutConditions() {
    this->setUp(Mode::MODE_1);
    this->setKind(1, OutputKind::ASYNC);
    this->setTimeout(2);
    // No pending mode
    this->sendFrame();
    this->invokeReturn(1);
    this->dispatchAll();
    this->tick(5);
    ASSERT_EVENTS_StatusTimeout_SIZE(0);
    // A pending mode with the same PACING output (MODE_3 shares output 1)
    this->setMode(Mode::MODE_3);
    this->tick(5);
    ASSERT_EVENTS_StatusTimeout_SIZE(0);
    this->finish(1);
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        if (i != 1) {
            this->finish(i);
        }
    }
    // A pending mode with another PACING output, but no return
    this->sendFrame();
    this->setMode(Mode::MODE_0);
    this->tick(5);
    ASSERT_EVENTS_StatusTimeout_SIZE(0);
    // All three hold: the timeout expires after 2 ticks
    this->invokeReturn(1);
    this->dispatchAll();
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_StatusTimeout_SIZE(0);
    this->tick();
    ASSERT_EVENTS_StatusTimeout_SIZE(1);
    ASSERT_EVENTS_StatusTimeout(0, 1, 2);
}

void ComFlowSplitterTester ::timeoutZeroWaits() {
    // The FPP default, loaded as at start-up with no stored value, is 0
    this->component.loadParameters();
    Fw::ParamValid valid = Fw::ParamValid::INVALID;
    ASSERT_EQ(this->component.paramGet_STATUS_TIMEOUT_TICKS(valid), 0U);
    ASSERT_EQ(valid, Fw::ParamValid::DEFAULT);
    this->setUp(Mode::MODE_0);
    this->setKind(0, OutputKind::RETURN_NOW);
    this->sendFrame();
    this->setMode(Mode::MODE_1);
    this->clearHistory();
    this->tick(1000);
    ASSERT_EVENTS_StatusTimeout_SIZE(0);
    EXPECT_EQ(this->stateOf(0), State::BUSY);
    // A value set back to 0 waits for ever too
    this->setTimeout(5);
    this->setTimeout(0);
    this->tick(1000);
    ASSERT_EVENTS_StatusTimeout_SIZE(0);
    ASSERT_EVENTS_ModeChanged_SIZE(0);
    // The count saturates at its limit instead of wrapping to 0
    constexpr U32 maxTicks = std::numeric_limits<U32>::max();
    this->component.m_timeoutTicks = maxTicks - 1;
    this->invoke_to_schedIn(0, 0);
    this->dispatchAll();
    ASSERT_EQ(this->component.m_timeoutTicks, maxTicks);
    this->invoke_to_schedIn(0, 0);
    this->dispatchAll();
    ASSERT_EQ(this->component.m_timeoutTicks, maxTicks);
    ASSERT_EVENTS_StatusTimeout_SIZE(0);
    // The largest timeout expires at the saturated count
    this->setTimeout(maxTicks);
    this->invoke_to_schedIn(0, 0);
    this->dispatchAll();
    ASSERT_EVENTS_StatusTimeout_SIZE(1);
    ASSERT_EVENTS_StatusTimeout(0, 0, maxTicks);
}

void ComFlowSplitterTester ::startTimeoutWait(U32 ticks) {
    this->setUp(Mode::MODE_0);
    this->setKind(0, OutputKind::RETURN_NOW);
    this->setTimeout(ticks);
    this->sendFrame();
    this->finish(1);
    this->finish(3);
    this->setMode(Mode::MODE_1);
}

void ComFlowSplitterTester ::timeoutParamChange(bool belowCount) {
    this->startTimeoutWait(10);
    this->clearHistory();
    if (belowCount) {
        // A value below the count already reached expires at the next tick
        this->tick(4);
        this->setTimeout(2);
        ASSERT_EVENTS_StatusTimeout_SIZE(0);
        this->tick();
        ASSERT_EVENTS_StatusTimeout_SIZE(1);
        ASSERT_EVENTS_StatusTimeout(0, 0, 2);
    } else {
        // A lower value above the count applies from the next tick
        this->tick(3);
        this->setTimeout(5);
        this->tick();
        ASSERT_EVENTS_StatusTimeout_SIZE(0);
        this->tick();
        ASSERT_EVENTS_StatusTimeout_SIZE(1);
        ASSERT_EVENTS_StatusTimeout(0, 0, 5);
    }
}

void ComFlowSplitterTester ::timeoutCountResets() {
    // A canceled mode resets the count
    this->startTimeoutWait(3);
    this->tick(2);
    this->setMode(Mode::MODE_0);
    this->setMode(Mode::MODE_1);
    this->clearHistory();
    this->tick(2);
    ASSERT_EVENTS_StatusTimeout_SIZE(0);
    // A late status, within the timeout, completes the frame and resets the count
    this->finish(0);
    ASSERT_EVENTS_ModeChanged_SIZE(1);
    ASSERT_EVENTS_ModeChanged(0, Mode::MODE_0, Mode::MODE_1, Trigger::FRAME_COMPLETE);
    this->setKind(1, OutputKind::RETURN_NOW);
    this->sendFrame();
    const FwIndexType copies[] = {0, 2};
    for (const FwIndexType i : copies) {
        this->finish(i);
    }
    this->setMode(Mode::MODE_2);
    this->clearHistory();
    this->tick(2);
    ASSERT_EVENTS_StatusTimeout_SIZE(0);
    this->tick();
    ASSERT_EVENTS_StatusTimeout_SIZE(1);
    ASSERT_EVENTS_StatusTimeout(0, 1, 3);
}

void ComFlowSplitterTester ::timeoutExpires() {
    this->startTimeoutWait(2);
    this->clearUpstream();
    this->tick();
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_StatusTimeout_SIZE(1);
    ASSERT_EVENTS_StatusTimeout(0, 0, 2);
    ASSERT_TLM_States(0, ComFlowSplitter_OutputStates({State::TIMED_OUT, State::READY, State::READY, State::READY}));
    ASSERT_EVENTS_ModeChanged_SIZE(1);
    ASSERT_EVENTS_ModeChanged(0, Mode::MODE_0, Mode::MODE_1, Trigger::STATUS_TIMEOUT);
    // The return went upstream before the timeout; then FAILURE, then the recovery SUCCESS
    const Up expected[] = {Up::FAILURE, Up::SUCCESS};
    this->assertUpstream(expected);
    EXPECT_EQ(this->stateOf(0), State::TIMED_OUT);
    this->sendFrame();
    this->assertGotOriginal(1);
}

void ComFlowSplitterTester ::lateStatusAfterTimeout(Fw::Success::T late) {
    this->startTimeoutWait(1);
    this->tick();
    ASSERT_EQ(this->stateOf(0), State::TIMED_OUT);
    this->clearUpstream();
    this->clearHistory();
    this->invokeStatus(0, late);
    this->dispatchAll();
    this->assertNoUpstream();
    ASSERT_EVENTS_SIZE(0);
    const State::T expected = (late == Fw::Success::SUCCESS) ? State::READY : State::NOT_READY;
    this->tick();
    ASSERT_TLM_States(0, ComFlowSplitter_OutputStates({expected, State::READY, State::READY, State::READY}));
}

void ComFlowSplitterTester ::lateSuccessPacesAgain(bool frameHeld) {
    // Output 0 times out in the change to MODE_1; MODE_0 then makes it PACING again
    this->startTimeoutWait(1);
    this->tick();
    ASSERT_EQ(this->stateOf(0), State::TIMED_OUT);
    if (frameHeld) {
        // A frame sent in MODE_0 is held until the late SUCCESS
        this->setMode(Mode::MODE_0);
        this->sendFrame();
        EXPECT_EQ(this->received(0), 1U);
        this->setKind(0, OutputKind::ASYNC);
        this->clearUpstream();
        this->invokeStatus(0, Fw::Success::SUCCESS);
        this->dispatchAll();
        EXPECT_EQ(this->received(0), 2U);
        this->assertGotOriginal(0);
        this->assertNoUpstream();
    } else {
        // Upstream waits after output 1's FAILURE in MODE_1: the late SUCCESS wakes it, once
        this->setNextStatus(1, Fw::Success::FAILURE);
        this->sendFrame();
        this->finish(1, Fw::Success::FAILURE);
        this->setMode(Mode::MODE_0);
        this->clearUpstream();
        this->invokeStatus(0, Fw::Success::SUCCESS);
        this->dispatchAll();
        const Up woken[] = {Up::SUCCESS};
        this->assertUpstream(woken);
    }
}

void ComFlowSplitterTester ::missingReturnNeverTimesOut() {
    this->setUp(Mode::MODE_0);
    this->setKind(0, OutputKind::ASYNC);
    this->setTimeout(3);
    this->sendFrame();
    this->setMode(Mode::MODE_1);
    this->clearHistory();
    this->tick(2);
    ASSERT_EVENTS_ReturnOverdue_SIZE(0);
    // At STATUS_TIMEOUT_TICKS the missing return is reported once, and still not timed out
    this->tick();
    ASSERT_EVENTS_ReturnOverdue_SIZE(1);
    ASSERT_EVENTS_ReturnOverdue(0, 0, 3);
    this->tick(100);
    ASSERT_EVENTS_ReturnOverdue_SIZE(1);
    ASSERT_EVENTS_StatusTimeout_SIZE(0);
    EXPECT_EQ(this->stateOf(0), State::BUSY);
    // The return ends the wait: the next frame out waits in full before it is reported
    this->finish(0);
    this->setKind(1, OutputKind::ASYNC);
    this->clearHistory();
    this->sendFrame();
    this->tick(2);
    ASSERT_EVENTS_ReturnOverdue_SIZE(0);
    this->tick();
    ASSERT_EVENTS_ReturnOverdue_SIZE(1);
    ASSERT_EVENTS_ReturnOverdue(0, 1, 3);
}

void ComFlowSplitterTester ::flushFromPacing() {
    this->setUp(Mode::MODE_0);
    this->clearHistory();
    this->invoke_to_flushIn(0, 0);
    this->dispatchAll();
    ASSERT_from_flushOut_SIZE(1);
    // Several calls before one dispatch invoke flushOut once
    this->clearHistory();
    this->invoke_to_flushIn(0, 0);
    this->invoke_to_flushIn(0, 0);
    this->invoke_to_flushIn(0, 0);
    this->dispatchAll();
    ASSERT_from_flushOut_SIZE(1);
    this->tick();
    ASSERT_TLM_FlushesIgnored(0, ComFlowSplitter_OutputCounts({0, 0, 0, 0}));
    // A call that arrives between the flag reset and the count exchange: the message it queues
    // finds no call (the earlier message took it), and invokes nothing
    this->clearHistory();
    this->invoke_to_flushIn(0, 0);
    this->component.m_flushQueued[0] = false;
    this->invoke_to_flushIn(0, 0);
    this->dispatchAll();
    ASSERT_from_flushOut_SIZE(1);
    this->tick();
    ASSERT_TLM_SIZE(0);
}

void ComFlowSplitterTester ::flushFromOthers() {
    this->setUp(Mode::MODE_0);
    this->clearHistory();
    this->invoke_to_flushIn(1, 0);
    this->invoke_to_flushIn(1, 0);
    this->invoke_to_flushIn(1, 0);
    this->invoke_to_flushIn(2, 0);
    this->dispatchAll();
    this->invoke_to_flushIn(3, 0);
    this->dispatchAll();
    ASSERT_from_flushOut_SIZE(0);
    this->tick();
    ASSERT_TLM_FlushesIgnored(0, ComFlowSplitter_OutputCounts({0, 3, 1, 1}));
    // In MODE_1, output 1 paces and output 0 is ignored
    this->setMode(Mode::MODE_1);
    this->clearHistory();
    this->invoke_to_flushIn(0, 0);
    this->invoke_to_flushIn(1, 0);
    this->dispatchAll();
    ASSERT_from_flushOut_SIZE(1);
    this->tick();
    ASSERT_TLM_FlushesIgnored(0, ComFlowSplitter_OutputCounts({1, 3, 1, 1}));
}

void ComFlowSplitterTester ::telemetryCounts() {
    this->setUp(Mode::MODE_0);
    this->clearHistory();
    // The first tick writes every channel
    this->tick();
    ASSERT_TLM_SIZE(7);
    ASSERT_TLM_Mode(0, Mode::MODE_0);
    ASSERT_TLM_States(0, ComFlowSplitter_OutputStates({State::READY, State::READY, State::READY, State::READY}));
    ASSERT_TLM_FramesSent(0, ComFlowSplitter_OutputCounts({0, 0, 0, 0}));
    ASSERT_TLM_FramesDropped(0, ComFlowSplitter_OutputCounts({0, 0, 0, 0}));
    ASSERT_TLM_FlushesIgnored(0, ComFlowSplitter_OutputCounts({0, 0, 0, 0}));
    ASSERT_TLM_UnexpectedStatuses(0, ComFlowSplitter_OutputCounts({0, 0, 0, 0}));
    ASSERT_TLM_StatusesDropped(0, 0U);
    // No change: nothing is written
    this->clearHistory();
    this->tick();
    ASSERT_TLM_SIZE(0);
    // Two frames: only the changed channel is written
    for (U32 frame = 0; frame < 2; frame++) {
        this->sendFrame();
        for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
            this->finish(i);
        }
    }
    this->clearHistory();
    this->tick();
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_FramesSent(0, ComFlowSplitter_OutputCounts({2, 2, 0, 2}));
}

void ComFlowSplitterTester ::ping() {
    this->configure(Mode::MODE_0);
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->dispatchAll();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
}

void ComFlowSplitterTester ::randomSetUp() {
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        this->setKind(i, static_cast<OutputKind>(STest::Pick::lowerUpper(0, NUM_KINDS - 1)));
    }
    // A random table: any output may pace, the last one included
    for (FwSizeType m = 0; m < Mode::NUM_CONSTANTS; m++) {
        const FwIndexType pacer = static_cast<FwIndexType>(STest::Pick::lowerUpper(0, NUM_OUTPUTS - 1));
        for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
            const bool bestEffort = (STest::Pick::lowerUpper(0, 1) == 1);
            this->m_table[m][static_cast<FwSizeType>(i)] =
                (i == pacer) ? Role::PACING : (bestEffort ? Role::BEST_EFFORT : Role::OFF);
        }
    }
    this->configure(static_cast<Mode::T>(STest::Pick::lowerUpper(0, Mode::NUM_CONSTANTS - 1)));
}

// ----------------------------------------------------------------------
// Handler overrides
// ----------------------------------------------------------------------

Fw::Buffer ComFlowSplitterTester ::from_bufferAllocate_handler(FwIndexType portNum, FwSizeType size) {
    this->pushFromPortEntry_bufferAllocate(size);
    EXPECT_LE(size, static_cast<FwSizeType>(POOL_BUFFER_SIZE));
    if (this->m_poolMode == PoolMode::NULL_BUFFER) {
        return Fw::Buffer();
    }
    for (FwIndexType k = 0; k < POOL_BUFFERS; k++) {
        if (!this->m_poolUsed[k]) {
            this->m_poolUsed[k] = true;
            FwSizeType allocated = size;
            if (this->m_poolMode == PoolMode::SHORT) {
                allocated = size - 1;
            } else if (this->m_poolMode == PoolMode::EMPTY) {
                allocated = 0;
            }
            return Fw::Buffer(this->m_pool[k], allocated, static_cast<U32>(k));
        }
    }
    ADD_FAILURE() << "copy pool exhausted";
    return Fw::Buffer();
}

void ComFlowSplitterTester ::from_bufferDeallocate_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    this->pushFromPortEntry_bufferDeallocate(fwBuffer);
    for (FwIndexType k = 0; k < POOL_BUFFERS; k++) {
        if (fwBuffer.getData() == this->m_pool[k]) {
            EXPECT_TRUE(this->m_poolUsed[k]) << "pool buffer " << k << " deallocated twice";
            EXPECT_EQ(fwBuffer.getContext(), static_cast<U32>(k));
            this->m_poolUsed[k] = false;
            return;
        }
    }
    ADD_FAILURE() << "deallocated a buffer that is not from the pool";
}

void ComFlowSplitterTester ::from_comStatusOut_handler(FwIndexType portNum, Fw::Success& condition) {
    this->pushFromPortEntry_comStatusOut(condition);
    ASSERT_LT(this->m_upstreamCount, static_cast<FwSizeType>(MAX_HISTORY_SIZE));
    const bool success = (condition.e == Fw::Success::SUCCESS);
    this->m_upstream[this->m_upstreamCount++] = success ? Up::SUCCESS : Up::FAILURE;
    // A status never comes between a frame and its return
    EXPECT_FALSE(this->m_frameUnreturned) << "status before the return of the frame";
    if (this->m_upstreamAwaitsStatus) {
        // The status of the frame: the PACING output's own status, or FAILURE on a timeout. The
        // frame completes, and the timeout count resets
        const Adapter& pacer = this->m_adapters[this->m_framePacer];
        EXPECT_EQ(success, !pacer.timedOut && (pacer.nextStatus == Fw::Success::SUCCESS))
            << "upstream status differs from output " << this->m_framePacer;
        this->m_upstreamAwaitsStatus = false;
        this->m_canSend = success;
        this->m_shadowTicks = 0;
    } else {
        // Start-up or recovery: only one SUCCESS for each wait
        EXPECT_TRUE(success) << "FAILURE with no frame";
        EXPECT_FALSE(this->m_canSend) << "a second start-up or recovery SUCCESS";
        this->m_canSend = true;
    }
}

void ComFlowSplitterTester ::from_dataReturnOut_handler(FwIndexType portNum,
                                                        Fw::Buffer& data,
                                                        const ComCfg::FrameContext& context) {
    this->pushFromPortEntry_dataReturnOut(data, context);
    ASSERT_LT(this->m_upstreamCount, static_cast<FwSizeType>(MAX_HISTORY_SIZE));
    this->m_upstream[this->m_upstreamCount++] = Up::RETURN;
    EXPECT_TRUE(this->m_frameUnreturned) << "return with no frame out";
    EXPECT_TRUE(this->m_frameDelivered) << "return of a frame never sent";
    EXPECT_EQ(data.getData(), this->m_frame.getData());
    EXPECT_EQ(data.getSize(), this->m_frame.getSize());
    EXPECT_EQ(context, this->m_frameContext);
    this->m_frameUnreturned = false;
    this->m_upstreamAwaitsStatus = true;
}

void ComFlowSplitterTester ::from_outDataOut_handler(FwIndexType portNum,
                                                     Fw::Buffer& data,
                                                     const ComCfg::FrameContext& context) {
    this->pushFromPortEntry_outDataOut(data, context);
    ASSERT_GE(portNum, 0);
    ASSERT_LT(portNum, static_cast<FwIndexType>(NUM_OUTPUTS));
    Adapter& adapter = this->m_adapters[portNum];
    // ComStub asserts on a frame while it is not ready
    EXPECT_TRUE(adapter.connected);
    EXPECT_TRUE(adapter.ready) << "output " << portNum << " got a frame while not ready";
    EXPECT_TRUE(this->m_frameUnreturned) << "frame or copy with no frame out upstream";
    const Role::T role = roleOf(this->m_shadowMode, portNum);
    adapter.lastWasOriginal = (data.getData() == this->m_frame.getData());
    if (adapter.lastWasOriginal) {
        EXPECT_FALSE(this->m_frameDelivered) << "the frame was sent twice";
        EXPECT_EQ(role, Role::PACING) << "original to output " << portNum;
        this->m_frameDelivered = true;
        this->m_framePacer = portNum;
        this->m_framesDelivered++;
        this->m_shadowReturnTicks = 0;
        this->m_shadowOverdue = false;
        // Each connected, ready BEST_EFFORT output must get a copy when the pool can give one
        for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
            const Adapter& other = this->m_adapters[i];
            this->m_copyOwed[i] = (roleOf(this->m_shadowMode, i) == Role::BEST_EFFORT) && other.connected &&
                                  other.ready && !this->m_unconnected.bufferAllocate &&
                                  (this->m_poolMode == PoolMode::NORMAL);
        }
    } else {
        EXPECT_EQ(role, Role::BEST_EFFORT) << "copy to output " << portNum;
        EXPECT_TRUE(this->m_frameDelivered) << "copy before its frame";
        this->m_copyOwed[portNum] = false;
    }
    adapter.lastBytesMatch =
        (data.getSize() == this->m_frame.getSize()) &&
        (::memcmp(data.getData(), this->m_frameSnapshot, static_cast<size_t>(data.getSize())) == 0);
    adapter.lastContextMatch = (context == this->m_frameContext);
    if (adapter.mutateOnSend) {
        data.getData()[0] = static_cast<U8>(data.getData()[0] ^ 0xFF);
    }
    adapter.received++;
    adapter.ready = false;
    adapter.owesReturn = true;
    adapter.owesStatus = true;
    adapter.buffer = data;
    adapter.context = context;
    switch (adapter.kind) {
        case OutputKind::SYNC:
            this->invokeReturn(portNum);
            this->invokeStatus(portNum, adapter.nextStatus);
            break;
        case OutputKind::RETURN_NOW:
            this->invokeReturn(portNum);
            break;
        case OutputKind::ASYNC:
            break;
        default:
            ADD_FAILURE() << "unknown output kind " << static_cast<U32>(adapter.kind);
            break;
    }
}

void ComFlowSplitterTester ::logIn_ACTIVITY_HI_ModeChanged(const Mode& oldMode,
                                                           const Mode& newMode,
                                                           const Trigger& trigger) {
    ComFlowSplitterTesterBase::logIn_ACTIVITY_HI_ModeChanged(oldMode, newMode, trigger);
    EXPECT_EQ(oldMode, this->m_shadowMode);
    EXPECT_NE(oldMode, newMode);
    if (trigger == Trigger::COMMAND) {
        EXPECT_FALSE(this->m_shadowPending);
        EXPECT_EQ(newMode, this->m_lastCommanded);
    } else {
        EXPECT_TRUE(this->m_shadowPending);
        EXPECT_EQ(newMode, this->m_shadowPendingMode);
        // The frame completed: its return and upstream status are done, and the trigger says why
        EXPECT_FALSE(this->m_frameUnreturned || this->m_upstreamAwaitsStatus);
        EXPECT_EQ(trigger == Trigger::STATUS_TIMEOUT, this->m_adapters[this->m_framePacer].timedOut);
    }
    this->m_modeChanges[trigger.e]++;
    this->m_shadowMode = newMode.e;
    this->m_shadowPending = false;
}

void ComFlowSplitterTester ::logIn_WARNING_HI_StatusTimeout(FwIndexType outputNum, U32 ticks) {
    ComFlowSplitterTesterBase::logIn_WARNING_HI_StatusTimeout(outputNum, ticks);
    ASSERT_GE(outputNum, 0);
    ASSERT_LT(outputNum, static_cast<FwIndexType>(NUM_OUTPUTS));
    EXPECT_EQ(outputNum, this->m_framePacer);
    EXPECT_TRUE(this->m_adapters[outputNum].owesStatus);
    EXPECT_FALSE(this->m_adapters[outputNum].owesReturn);
    this->m_adapters[outputNum].timedOut = true;
    this->m_timeouts++;
}

void ComFlowSplitterTester ::logIn_WARNING_HI_ReturnOverdue(FwIndexType outputNum, U32 ticks) {
    ComFlowSplitterTesterBase::logIn_WARNING_HI_ReturnOverdue(outputNum, ticks);
    EXPECT_EQ(outputNum, this->m_framePacer);
    EXPECT_TRUE(this->m_frameDelivered && this->m_frameUnreturned) << "ReturnOverdue with the frame returned";
    EXPECT_FALSE(this->m_shadowOverdue) << "a second ReturnOverdue for one frame";
    EXPECT_EQ(ticks, this->m_timeoutParam);
    this->m_shadowOverdue = true;
    this->m_returnOverdues++;
}

// ----------------------------------------------------------------------
// Helper functions: setup
// ----------------------------------------------------------------------

void ComFlowSplitterTester ::connectPortsExcept(const Unconnected& unconnected) {
    // Special ports
    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
    this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
    this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
#if FW_ENABLE_TEXT_LOGGING == 1
    this->component.set_logTextOut_OutputPort(0, this->get_from_logTextOut(0));
#endif
    this->component.set_prmGetOut_OutputPort(0, this->get_from_prmGetOut(0));
    this->component.set_prmSetOut_OutputPort(0, this->get_from_prmSetOut(0));
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
    this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
    // Typed input ports
    this->connect_to_dataIn(0, this->component.get_dataIn_InputPort(0));
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        this->connect_to_flushIn(i, this->component.get_flushIn_InputPort(i));
        this->connect_to_outComStatusIn(i, this->component.get_outComStatusIn_InputPort(i));
        this->connect_to_outDataReturnIn(i, this->component.get_outDataReturnIn_InputPort(i));
    }
    this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
    this->connect_to_schedIn(0, this->component.get_schedIn_InputPort(0));
    // Typed output ports
    if (!unconnected.bufferAllocate) {
        this->component.set_bufferAllocate_OutputPort(0, this->get_from_bufferAllocate(0));
    }
    if (!unconnected.bufferDeallocate) {
        this->component.set_bufferDeallocate_OutputPort(0, this->get_from_bufferDeallocate(0));
    }
    if (!unconnected.comStatusOut) {
        this->component.set_comStatusOut_OutputPort(0, this->get_from_comStatusOut(0));
    }
    if (!unconnected.dataReturnOut) {
        this->component.set_dataReturnOut_OutputPort(0, this->get_from_dataReturnOut(0));
    }
    if (!unconnected.flushOut) {
        this->component.set_flushOut_OutputPort(0, this->get_from_flushOut(0));
    }
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        if (!unconnected.outDataOut[i]) {
            this->component.set_outDataOut_OutputPort(i, this->get_from_outDataOut(i));
        }
    }
    if (!unconnected.pingOut) {
        this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
    }
}

ComFlowSplitter_ModeTable ComFlowSplitterTester ::testTable() {
    return ComFlowSplitter_ModeTable({
        ComFlowSplitter_ModeRow({Role::PACING, Role::BEST_EFFORT, Role::OFF, Role::BEST_EFFORT}),  // MODE_0
        ComFlowSplitter_ModeRow({Role::BEST_EFFORT, Role::PACING, Role::BEST_EFFORT, Role::OFF}),  // MODE_1
        ComFlowSplitter_ModeRow({Role::OFF, Role::OFF, Role::PACING, Role::BEST_EFFORT}),          // MODE_2
        ComFlowSplitter_ModeRow({Role::OFF, Role::PACING, Role::OFF, Role::BEST_EFFORT}),          // MODE_3
    });
}

FwIndexType ComFlowSplitterTester ::pacerOf(Mode::T mode) const {
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        if (this->roleOf(mode, i) == Role::PACING) {
            return i;
        }
    }
    ADD_FAILURE() << "mode " << static_cast<U32>(mode) << " has no PACING output";
    return 0;
}

Role::T ComFlowSplitterTester ::roleOf(Mode::T mode, FwIndexType outputNum) const {
    return this->m_table[static_cast<FwSizeType>(mode)][static_cast<FwSizeType>(outputNum)].e;
}

Fw::String ComFlowSplitterTester ::assertPattern() {
    return Fw::String("ComFlowSplitter\\.cpp:[0-9]+");
}

void ComFlowSplitterTester ::configure(Mode::T mode) {
    this->component.configure(this->m_table, mode);
    this->m_shadowMode = mode;
    this->m_lastCommanded = mode;
}

void ComFlowSplitterTester ::setUp(Mode::T mode) {
    this->configure(mode);
    this->startAll();
}

void ComFlowSplitterTester ::startAll() {
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        if (this->m_adapters[i].connected) {
            this->invokeStatus(i, Fw::Success::SUCCESS);
        }
    }
    this->dispatchAll();
    ASSERT_TRUE(this->m_canSend);
}

void ComFlowSplitterTester ::setKind(FwIndexType outputNum, OutputKind kind) {
    this->m_adapters[outputNum].kind = kind;
}

ComFlowSplitterTester::OutputKind ComFlowSplitterTester ::holdingKind() const {
    return (this->m_kind == OutputKind::SYNC) ? OutputKind::ASYNC : this->m_kind;
}

// ----------------------------------------------------------------------
// Helper functions: stimulus
// ----------------------------------------------------------------------

void ComFlowSplitterTester ::dispatchAll() {
    for (FwSizeType n = 0; n < DISPATCH_BOUND; n++) {
        if (this->component.m_queue.getMessagesAvailable() == 0) {
            return;
        }
        const ComFlowSplitterComponentBase::MsgDispatchStatus status = this->dispatchOne(this->component);
        ASSERT_EQ(status, ComFlowSplitterComponentBase::MSG_DISPATCH_OK);
        // A fan-out sends the frame and its copies in one dispatch
        for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
            ASSERT_FALSE(this->m_copyOwed[i]) << "ready BEST_EFFORT output " << i << " got no copy";
        }
    }
    FAIL() << "the queue did not drain";
}

void ComFlowSplitterTester ::dataInAndDispatch(Fw::Buffer& frame, const ComCfg::FrameContext& context) {
    this->invoke_to_dataIn(0, frame, context);
    this->dispatchAll();
}

void ComFlowSplitterTester ::returnAndDispatch(FwIndexType outputNum,
                                               Fw::Buffer& data,
                                               const ComCfg::FrameContext& context) {
    this->invoke_to_outDataReturnIn(outputNum, data, context);
    this->dispatchAll();
}

void ComFlowSplitterTester ::statusAndDispatch(FwIndexType outputNum, Fw::Success& condition) {
    this->invoke_to_outComStatusIn(outputNum, condition);
    this->dispatchAll();
}

void ComFlowSplitterTester ::pingAndDispatch(U32 key) {
    this->invoke_to_pingIn(0, key);
    this->dispatchAll();
}

void ComFlowSplitterTester ::invokeFrame() {
    ASSERT_TRUE(this->m_canSend) << "upstream sends one frame for each SUCCESS";
    const FwSizeType size = STest::Pick::lowerUpper(1, static_cast<U32>(FRAME_MAX_SIZE));
    for (FwSizeType i = 0; i < size; i++) {
        this->m_frameData[i] = static_cast<U8>(STest::Pick::lowerUpper(0, 0xFF));
    }
    (void)::memcpy(this->m_frameSnapshot, this->m_frameData, static_cast<size_t>(size));
    this->m_frame = Fw::Buffer(this->m_frameData, size);
    this->m_frameContext = ComCfg::FrameContext();
    this->m_frameContext.set_vcId(static_cast<U8>(STest::Pick::lowerUpper(0, 7)));
    this->m_frameContext.set_sequenceCount(static_cast<U16>(STest::Pick::lowerUpper(0x80, 0x3FFF)));
    this->m_frameContext.set_firstHeaderPointer(static_cast<U16>(STest::Pick::lowerUpper(0, 0x7FF)));
    this->m_frameContext.set_comQueueIndex(static_cast<FwIndexType>(STest::Pick::lowerUpper(1, 100)));
    this->m_canSend = false;
    this->m_frameUnreturned = true;
    this->m_frameDelivered = false;
    Fw::Buffer frame = this->m_frame;
    this->invoke_to_dataIn(0, frame, this->m_frameContext);
}

void ComFlowSplitterTester ::sendFrame() {
    this->invokeFrame();
    this->dispatchAll();
}

void ComFlowSplitterTester ::invokeReturn(FwIndexType outputNum) {
    Adapter& adapter = this->m_adapters[outputNum];
    ASSERT_TRUE(adapter.owesReturn) << "output " << outputNum << " holds nothing";
    adapter.owesReturn = false;
    this->invoke_to_outDataReturnIn(outputNum, adapter.buffer, adapter.context);
    adapter.ready = !adapter.owesStatus && (adapter.nextStatus == Fw::Success::SUCCESS);
}

void ComFlowSplitterTester ::invokeStatus(FwIndexType outputNum, Fw::Success::T status) {
    Adapter& adapter = this->m_adapters[outputNum];
    if (adapter.owesStatus) {
        adapter.owesStatus = false;
        adapter.timedOut = false;
        adapter.nextStatus = status;
        adapter.ready = !adapter.owesReturn && (status == Fw::Success::SUCCESS);
    } else if (!adapter.owesReturn && !adapter.ready && (status == Fw::Success::SUCCESS)) {
        // Start-up or recovery
        adapter.ready = adapter.connected;
        adapter.nextStatus = Fw::Success::SUCCESS;
    }
    Fw::Success condition = status;
    this->invoke_to_outComStatusIn(outputNum, condition);
}

void ComFlowSplitterTester ::finish(FwIndexType outputNum, Fw::Success::T status) {
    Adapter& adapter = this->m_adapters[outputNum];
    if (adapter.owesReturn) {
        this->invokeReturn(outputNum);
    }
    if (adapter.owesStatus) {
        this->invokeStatus(outputNum, status);
    }
    this->dispatchAll();
}

void ComFlowSplitterTester ::setNextStatus(FwIndexType outputNum, Fw::Success::T status) {
    this->m_adapters[outputNum].nextStatus = status;
}

void ComFlowSplitterTester ::invokeSetMode(Mode::T mode) {
    const U32 before = static_cast<U32>(this->cmdResponseHistory->size());
    const U32 cmdSeq = this->m_cmdSeq++;
    this->sendCmd_SET_MODE(0, cmdSeq, mode);
    ASSERT_CMD_RESPONSE_SIZE(before + 1);
    ASSERT_CMD_RESPONSE(before, ComFlowSplitterComponentBase::OPCODE_SET_MODE, cmdSeq, Fw::CmdResponse::OK);
    this->m_lastCommanded = mode;
}

void ComFlowSplitterTester ::setMode(Mode::T mode) {
    const bool out = this->shadowFrameOut();
    this->invokeSetMode(mode);
    // The shadow of the pending mode (SDD section 3.5, SET_MODE)
    if (out) {
        if (mode != this->m_shadowMode) {
            this->m_shadowPending = true;
            this->m_shadowPendingMode = mode;
        } else {
            this->m_shadowPending = false;
        }
    }
    this->dispatchAll();
    if (!out) {
        // With no frame out the mode applies when the command is processed
        EXPECT_EQ(this->m_shadowMode, mode) << "mode not applied";
    }
    if (!this->shadowTimeoutCounts()) {
        this->m_shadowTicks = 0;
    }
}

void ComFlowSplitterTester ::setTimeout(U32 ticks) {
    this->paramSet_STATUS_TIMEOUT_TICKS(ticks, Fw::ParamValid::VALID);
    const U32 before = static_cast<U32>(this->cmdResponseHistory->size());
    this->paramSend_STATUS_TIMEOUT_TICKS(0, 0);
    ASSERT_CMD_RESPONSE_SIZE(before + 1);
    ASSERT_CMD_RESPONSE(before, ComFlowSplitterComponentBase::OPCODE_STATUS_TIMEOUT_TICKS_SET, 0, Fw::CmdResponse::OK);
    this->m_timeoutParam = ticks;
}

void ComFlowSplitterTester ::tick(U32 count) {
    for (U32 n = 0; n < count; n++) {
        if (this->shadowTimeoutCounts()) {
            this->m_shadowTicks++;
        } else {
            this->m_shadowTicks = 0;
        }
        const bool awaitReturn = this->m_frameDelivered && this->m_frameUnreturned && (this->m_timeoutParam != 0);
        this->m_shadowReturnTicks = awaitReturn ? (this->m_shadowReturnTicks + 1) : 0;
        const bool overdue =
            awaitReturn && !this->m_shadowOverdue && (this->m_shadowReturnTicks >= this->m_timeoutParam);
        const U32 overduesBefore = this->m_returnOverdues;
        const U32 timeoutsBefore = this->m_timeouts;
        const bool expire =
            (this->m_shadowTicks > 0) && (this->m_timeoutParam != 0) && (this->m_shadowTicks >= this->m_timeoutParam);
        this->invoke_to_schedIn(0, 0);
        this->dispatchAll();
        EXPECT_EQ(this->m_timeouts, timeoutsBefore + (expire ? 1U : 0U)) << "tick " << this->m_shadowTicks;
        EXPECT_EQ(this->m_returnOverdues, overduesBefore + (overdue ? 1U : 0U)) << "tick " << this->m_shadowReturnTicks;
        if (expire) {
            this->m_shadowTicks = 0;
        }
    }
}

// ----------------------------------------------------------------------
// Helper functions: checks
// ----------------------------------------------------------------------

void ComFlowSplitterTester ::assertGotOriginal(FwIndexType outputNum) const {
    const Adapter& adapter = this->m_adapters[outputNum];
    EXPECT_GT(adapter.received, 0U) << "output " << outputNum;
    EXPECT_TRUE(adapter.lastWasOriginal) << "output " << outputNum;
    EXPECT_TRUE(adapter.lastBytesMatch) << "output " << outputNum;
    EXPECT_TRUE(adapter.lastContextMatch) << "output " << outputNum;
    EXPECT_EQ(this->m_framePacer, outputNum);
}

void ComFlowSplitterTester ::assertGotCopy(FwIndexType outputNum) const {
    const Adapter& adapter = this->m_adapters[outputNum];
    EXPECT_GT(adapter.received, 0U) << "output " << outputNum;
    EXPECT_FALSE(adapter.lastWasOriginal) << "output " << outputNum;
    EXPECT_TRUE(adapter.lastBytesMatch) << "output " << outputNum;
    EXPECT_TRUE(adapter.lastContextMatch) << "output " << outputNum;
    EXPECT_TRUE(adapter.owesReturn || adapter.kind != OutputKind::ASYNC) << "output " << outputNum;
}

U32 ComFlowSplitterTester ::received(FwIndexType outputNum) const {
    return this->m_adapters[outputNum].received;
}

void ComFlowSplitterTester ::assertNoUpstream() const {
    this->assertUpstreamCalls(nullptr, 0);
}

void ComFlowSplitterTester ::assertUpstreamCalls(const UpstreamCall* calls, FwSizeType count) const {
    ASSERT_EQ(this->m_upstreamCount, count);
    for (FwSizeType i = 0; i < count; i++) {
        EXPECT_EQ(static_cast<U8>(this->m_upstream[i]), static_cast<U8>(calls[i])) << "upstream call " << i;
    }
}

void ComFlowSplitterTester ::clearUpstream() {
    this->m_upstreamCount = 0;
}

ComFlowSplitter_OutputState::T ComFlowSplitterTester ::stateOf(FwIndexType outputNum) const {
    return this->component.m_states[outputNum];
}

FwIndexType ComFlowSplitterTester ::poolInUse() const {
    FwIndexType count = 0;
    for (FwIndexType k = 0; k < POOL_BUFFERS; k++) {
        if (this->m_poolUsed[k]) {
            count++;
        }
    }
    return count;
}

ComFlowSplitter_OutputState::T ComFlowSplitterTester ::expectedState(FwIndexType outputNum) const {
    const Adapter& adapter = this->m_adapters[outputNum];
    if (!adapter.connected) {
        return State::NOT_READY;
    }
    if (adapter.timedOut) {
        return State::TIMED_OUT;
    }
    if (adapter.owesReturn || adapter.owesStatus) {
        return State::BUSY;
    }
    return adapter.ready ? State::READY : State::NOT_READY;
}

void ComFlowSplitterTester ::checkInvariants() const {
    ASSERT_EQ(this->component.m_queue.getMessagesAvailable(), 0U);
    ASSERT_EQ(this->component.m_mode, this->m_shadowMode);
    FwIndexType copiesOut = 0;
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        ASSERT_EQ(this->stateOf(i), this->expectedState(i)) << "output " << i;
        ASSERT_EQ(this->component.m_framesSent[i], this->m_adapters[i].received) << "output " << i;
        if (this->m_adapters[i].owesReturn && !this->m_adapters[i].lastWasOriginal) {
            copiesOut++;
        }
    }
    ASSERT_EQ(this->poolInUse(), copiesOut);
    ASSERT_FALSE(!this->shadowFrameOut() && this->m_shadowPending) << "a pending mode outlived its frame";
    const FwIndexType pacer = pacerOf(this->m_shadowMode);
    const bool pacerReady = (this->expectedState(pacer) == State::READY);
    // A ready PACING output never leaves a frame held or upstream waiting for SUCCESS
    if (this->m_frameUnreturned && !this->m_frameDelivered) {
        ASSERT_FALSE(pacerReady) << "frame held while output " << pacer << " is ready";
    }
    if (!this->m_frameUnreturned && !this->m_upstreamAwaitsStatus && !this->m_canSend) {
        ASSERT_FALSE(pacerReady) << "upstream waits while output " << pacer << " is ready";
    }
}

void ComFlowSplitterTester ::checkTelemetry() {
    // Each channel is written on change, so its value is the last one written
    if (this->tlmHistory_Mode->size() > 0) {
        this->m_tlmMode = this->tlmHistory_Mode->at(this->tlmHistory_Mode->size() - 1).arg.e;
    }
    if (this->tlmHistory_States->size() > 0) {
        this->m_tlmStates = this->tlmHistory_States->at(this->tlmHistory_States->size() - 1).arg;
    }
    if (this->tlmHistory_FramesSent->size() > 0) {
        this->m_tlmFramesSent = this->tlmHistory_FramesSent->at(this->tlmHistory_FramesSent->size() - 1).arg;
    }
    ASSERT_EQ(this->m_tlmMode, this->m_shadowMode);
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        const FwSizeType index = static_cast<FwSizeType>(i);
        ASSERT_EQ(this->m_tlmStates[index], this->expectedState(i)) << "States of output " << i;
        ASSERT_EQ(this->m_tlmFramesSent[index], this->m_adapters[i].received) << "FramesSent of output " << i;
    }
}

bool ComFlowSplitterTester ::shadowTimeoutCounts() const {
    const bool returnedAwaitingStatus = this->m_frameDelivered && this->m_upstreamAwaitsStatus;
    return returnedAwaitingStatus && this->m_shadowPending &&
           (pacerOf(this->m_shadowPendingMode) != this->m_framePacer) &&
           this->m_adapters[this->m_framePacer].owesStatus;
}

bool ComFlowSplitterTester ::shadowFrameOut() const {
    return this->m_frameDelivered && (this->m_frameUnreturned || this->m_upstreamAwaitsStatus);
}

void ComFlowSplitterTester ::checkRunReach() const {
    EXPECT_GT(this->m_framesDelivered, 0U);
    EXPECT_GT(this->m_modeChanges[Trigger::COMMAND], 0U);
    // A frame stays out only at a PACING output that answers after its send; a timeout also
    // needs a mode with another PACING output
    bool canHold = false;
    bool canTimeOut = false;
    for (FwSizeType m = 0; m < Mode::NUM_CONSTANTS; m++) {
        const FwIndexType pacer = this->pacerOf(static_cast<Mode::T>(m));
        if (this->m_adapters[pacer].kind == OutputKind::SYNC) {
            continue;
        }
        canHold = true;
        for (FwSizeType other = 0; other < Mode::NUM_CONSTANTS; other++) {
            canTimeOut = canTimeOut || (this->pacerOf(static_cast<Mode::T>(other)) != pacer);
        }
    }
    if (canHold) {
        EXPECT_GT(this->m_modeChanges[Trigger::FRAME_COMPLETE], 0U);
    }
    if (canTimeOut) {
        EXPECT_GT(this->m_timeouts, 0U);
        EXPECT_GT(this->m_modeChanges[Trigger::STATUS_TIMEOUT], 0U);
    }
}

}  // namespace Svc
