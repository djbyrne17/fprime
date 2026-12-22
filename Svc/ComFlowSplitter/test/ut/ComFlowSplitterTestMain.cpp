// ======================================================================
// \title  ComFlowSplitterTestMain.cpp
// \author djbyrne
// \brief  cpp file for ComFlowSplitter component test main function
//
// The tests are those of the SDD's unit-test list (section 7.1), in its order. The TEST_P tests
// run once for each kind of output (OutputKind). The TEST tests choose the kind of each output
// that the behavior under test needs; the randomized test picks a random kind for each output.
// ======================================================================

#include "ComFlowSplitterTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

namespace {

using Kind = Svc::ComFlowSplitterTester::OutputKind;
using Mode = Svc::ComFlowSplitterCfg::ComFlowMode;
using Unconnected = Svc::ComFlowSplitterTester::Unconnected;

constexpr FwSizeType QUEUE_DEPTH = Svc::ComFlowSplitterTester::TEST_INSTANCE_QUEUE_DEPTH;

//! Test fixture that runs a test once for each kind of output
class ComFlowSplitterKinds : public ::testing::TestWithParam<Kind> {};

INSTANTIATE_TEST_SUITE_P(Outputs, ComFlowSplitterKinds, ::testing::Values(Kind::SYNC, Kind::ASYNC, Kind::RETURN_NOW));

}  // namespace

TEST_P(ComFlowSplitterKinds, configureStoresTable) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-001");
    COMMENT("The initial mode and its roles route the first frame");
    for (U8 mode = 0; mode < Mode::NUM_CONSTANTS; mode++) {
        Svc::ComFlowSplitterTester tester(GetParam());
        tester.configureStoresTable(static_cast<Mode::T>(mode));
    }
}

TEST(ComFlowSplitter, configureAssertsPacingCount) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-002");
    COMMENT("A row with zero or two PACING outputs asserts");
    Svc::ComFlowSplitterTester tester;
    tester.configureAssertsPacingCount();
}

TEST(ComFlowSplitter, configureAssertsInitialMode) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-003");
    COMMENT("An initial mode that is not a ComFlowMode constant asserts");
    Svc::ComFlowSplitterTester tester;
    tester.configureAssertsInitialMode();
}

TEST(ComFlowSplitter, configureAssertsPorts) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-039");
    REQUIREMENT("SVC-COMFLOWSPLITTER-047");
    COMMENT("Each unconnected Table 4 port, and an unconnected PACING output, asserts");
    Svc::ComFlowSplitterTester::configureAssertsPorts();
}

TEST_P(ComFlowSplitterKinds, unconnectedBestEffort) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-040");
    REQUIREMENT("SVC-COMFLOWSPLITTER-054");
    COMMENT("An unconnected BEST_EFFORT output stays NOT_READY; its copies are counted, with no event");
    Unconnected unconnected;
    unconnected.outDataOut[3] = true;
    Svc::ComFlowSplitterTester tester(GetParam(), unconnected, QUEUE_DEPTH);
    tester.unconnectedBestEffort();
}

TEST(ComFlowSplitter, optionalPortsUnconnected) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-035");
    REQUIREMENT("SVC-COMFLOWSPLITTER-036");
    REQUIREMENT("SVC-COMFLOWSPLITTER-038");
    COMMENT("Unconnected flushOut and pingOut cause no call and no assert");
    Unconnected unconnected;
    unconnected.flushOut = true;
    unconnected.pingOut = true;
    Svc::ComFlowSplitterTester tester(Kind::SYNC, unconnected, QUEUE_DEPTH);
    tester.optionalPortsUnconnected();
}

TEST(ComFlowSplitter, configureOnce) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-049");
    COMMENT("A second configure(), and any input before configure(), asserts");
    Svc::ComFlowSplitterTester tester;
    tester.configureOnce();
}

TEST(ComFlowSplitter, configureAssertsQueueDepth) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-004");
    COMMENT("A queue one shorter than MinQueueDepth asserts");
    Svc::ComFlowSplitterTester::configureAssertsQueueDepth();
}

TEST(ComFlowSplitter, startupSuccess) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-017");
    REQUIREMENT("SVC-COMFLOWSPLITTER-018");
    REQUIREMENT("SVC-COMFLOWSPLITTER-052");
    COMMENT("Every output starts NOT_READY; only the PACING start-up SUCCESS goes upstream, once");
    Svc::ComFlowSplitterTester tester;
    tester.startupSuccess();
}

TEST_P(ComFlowSplitterKinds, nominalFrame) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-006");
    REQUIREMENT("SVC-COMFLOWSPLITTER-015");
    REQUIREMENT("SVC-COMFLOWSPLITTER-016");
    COMMENT("A frame reaches the PACING output; its return and status go upstream in order");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.nominalFrame();
}

TEST_P(ComFlowSplitterKinds, holdUntilPacingReady) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-007");
    REQUIREMENT("SVC-COMFLOWSPLITTER-009");
    COMMENT("A frame waits for the PACING output's SUCCESS, then goes out with its copies");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.holdUntilPacingReady();
}

TEST_P(ComFlowSplitterKinds, copiesToReadyBestEffort) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-008");
    REQUIREMENT("SVC-COMFLOWSPLITTER-012");
    REQUIREMENT("SVC-COMFLOWSPLITTER-014");
    COMMENT("Each ready BEST_EFFORT output gets an equal copy in its own buffer");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.copiesToReadyBestEffort();
}

TEST_P(ComFlowSplitterKinds, copiesFilledBeforePacingSend) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-014");
    COMMENT("A PACING output that changes the bytes in its send leaves every copy equal to the input");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.copiesFilledBeforePacingSend();
}

TEST_P(ComFlowSplitterKinds, offAndNotReadyGetNothing) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-010");
    COMMENT("OFF, NOT_READY, BUSY and TIMED_OUT outputs get no frame");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.offAndNotReadyGetNothing();
}

TEST_P(ComFlowSplitterKinds, bestEffortDropsCounted) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-011");
    REQUIREMENT("SVC-COMFLOWSPLITTER-030");
    COMMENT("A BEST_EFFORT output not ready increments its FramesDropped entry and emits FrameDropped");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.bestEffortDropsCounted();
}

TEST_P(ComFlowSplitterKinds, copyAllocationFails) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-013");
    REQUIREMENT("SVC-COMFLOWSPLITTER-030");
    COMMENT("An invalid or short buffer drops the copy, warns, and the frame still goes out");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.copyAllocationFails();
}

TEST_P(ComFlowSplitterKinds, noAllocatorNoCopies) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-011");
    REQUIREMENT("SVC-COMFLOWSPLITTER-046");
    COMMENT("With bufferAllocate unconnected, copies are dropped and counted with no event");
    Unconnected unconnected;
    unconnected.bufferAllocate = true;
    unconnected.bufferDeallocate = true;
    Svc::ComFlowSplitterTester tester(GetParam(), unconnected, QUEUE_DEPTH);
    tester.noAllocatorNoCopies();
}

TEST_P(ComFlowSplitterKinds, slowBestEffortNoStall) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-042");
    COMMENT("A BEST_EFFORT output that never answers does not delay upstream");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.slowBestEffortNoStall();
}

TEST(ComFlowSplitter, returnDuringSend) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-048");
    COMMENT("A return and status inside the send are handled after the send, in order");
    Svc::ComFlowSplitterTester tester;
    tester.returnDuringSend();
}

TEST_P(ComFlowSplitterKinds, statusBeforeReturn) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-015");
    REQUIREMENT("SVC-COMFLOWSPLITTER-016");
    COMMENT("A PACING status before the return is held until the return");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.statusBeforeReturn();
}

TEST_P(ComFlowSplitterKinds, pacingFailureAndRecovery) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-016");
    REQUIREMENT("SVC-COMFLOWSPLITTER-018");
    COMMENT("FAILURE goes upstream; the recovery SUCCESS goes upstream once");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.pacingFailureAndRecovery();
}

TEST_P(ComFlowSplitterKinds, bestEffortFailureStaysLocal) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-017");
    REQUIREMENT("SVC-COMFLOWSPLITTER-019");
    COMMENT("A BEST_EFFORT FAILURE and recovery change only that output's state");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.bestEffortFailureStaysLocal();
}

TEST(ComFlowSplitter, statesTelemetry) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-019");
    COMMENT("States shows every output's state, OFF outputs included");
    Svc::ComFlowSplitterTester tester;
    tester.statesTelemetry();
}

TEST(ComFlowSplitter, unexpectedStatus) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-020");
    COMMENT("A status that does not apply is counted, warned and changes nothing");
    Svc::ComFlowSplitterTester tester;
    tester.unexpectedStatus();
}

TEST(ComFlowSplitter, statusFromUnconnectedOutput) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-055");
    COMMENT("A status from an output with outDataOut unconnected is counted and changes nothing");
    Unconnected unconnected;
    unconnected.outDataOut[3] = true;
    Svc::ComFlowSplitterTester tester(Kind::SYNC, unconnected, QUEUE_DEPTH);
    tester.statusFromUnconnectedOutput();
}

TEST(ComFlowSplitter, returnWithNothingOutAsserts) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-021");
    COMMENT("A return on an output with nothing out asserts");
    Svc::ComFlowSplitterTester tester;
    tester.returnWithNothingOutAsserts();
}

TEST_P(ComFlowSplitterKinds, secondFrameAsserts) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-022");
    COMMENT("A frame while one is held or out asserts");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.secondFrameAsserts();
}

TEST(ComFlowSplitter, badFrameAsserts) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-050");
    COMMENT("An invalid frame, or a frame while upstream awaits start-up or recovery, asserts");
    Svc::ComFlowSplitterTester tester;
    tester.badFrameAsserts();
}

TEST(ComFlowSplitter, statusQueueOverflow) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-023");
    COMMENT("Statuses beyond MaxQueuedStatuses for one output are dropped and counted");
    Svc::ComFlowSplitterTester tester;
    tester.statusQueueOverflow();
}

TEST(ComFlowSplitter, fullQueueNoAssert) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-057");
    COMMENT("On a full queue no input asserts; SET_MODE completes EXECUTION_ERROR, and later inputs work");
    Svc::ComFlowSplitterTester tester;
    tester.fullQueueNoAssert();
}

TEST_P(ComFlowSplitterKinds, modeOnlyByCommand) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-024");
    COMMENT("No sequence of frames, statuses or flushes changes the mode");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.modeOnlyByCommand();
}

TEST_P(ComFlowSplitterKinds, setModeIdle) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-025");
    REQUIREMENT("SVC-COMFLOWSPLITTER-028");
    REQUIREMENT("SVC-COMFLOWSPLITTER-030");
    COMMENT("In IDLE the mode applies at once with trigger COMMAND");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.setModeIdle();
}

TEST_P(ComFlowSplitterKinds, setModeHolding) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-025");
    COMMENT("In HOLDING the mode applies at once and the frame goes out under it");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.setModeHolding();
}

TEST_P(ComFlowSplitterKinds, setModeOut) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-026");
    REQUIREMENT("SVC-COMFLOWSPLITTER-030");
    COMMENT("With a frame out the mode is pending, then applies at FRAME_COMPLETE");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.setModeOut();
}

TEST_P(ComFlowSplitterKinds, setModeReplaceAndCancel) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-027");
    REQUIREMENT("SVC-COMFLOWSPLITTER-030");
    REQUIREMENT("SVC-COMFLOWSPLITTER-041");
    COMMENT("A second mode replaces the pending one; the mode in effect cancels it");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.setModeReplaceAndCancel();
}

TEST(ComFlowSplitter, setModeBurst) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-027");
    REQUIREMENT("SVC-COMFLOWSPLITTER-028");
    COMMENT("Several commands before dispatch apply only the last mode");
    Svc::ComFlowSplitterTester tester;
    tester.setModeBurst();
}

TEST(ComFlowSplitter, setModeUndefined) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-029");
    COMMENT("An undefined mode completes FORMAT_ERROR and the mode is unchanged");
    Svc::ComFlowSplitterTester tester;
    tester.setModeUndefined();
}

TEST_P(ComFlowSplitterKinds, setModeWakesUpstream) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-018");
    REQUIREMENT("SVC-COMFLOWSPLITTER-025");
    COMMENT("A mode with a ready PACING output sends a waiting upstream one SUCCESS");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.setModeWakesUpstream();
}

TEST_P(ComFlowSplitterKinds, pacerBusyWithCopyAtModeChange) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-018");
    COMMENT("A new PACING output busy with a copy wakes a waiting upstream on its SUCCESS");
    Svc::ComFlowSplitterTester tester(GetParam());
    tester.pacerBusyWithCopyAtModeChange();
}

TEST(ComFlowSplitter, timeoutConditions) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-031");
    COMMENT("Ticks count only with a pending pacer change, a return, and no status");
    Svc::ComFlowSplitterTester tester;
    tester.timeoutConditions();
}

TEST(ComFlowSplitter, timeoutZeroWaits) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-032");
    COMMENT("With STATUS_TIMEOUT_TICKS 0 no number of ticks times out");
    Svc::ComFlowSplitterTester tester;
    tester.timeoutZeroWaits();
}

TEST(ComFlowSplitter, timeoutParamChange) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-051");
    COMMENT("A new value applies from the next tick; one below the count expires then");
    {
        Svc::ComFlowSplitterTester tester;
        tester.timeoutParamChange(false);
    }
    {
        Svc::ComFlowSplitterTester tester;
        tester.timeoutParamChange(true);
    }
}

TEST(ComFlowSplitter, timeoutCountResets) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-053");
    COMMENT("A late status, or a canceled mode, resets the count; a later timeout waits in full");
    Svc::ComFlowSplitterTester tester;
    tester.timeoutCountResets();
}

TEST(ComFlowSplitter, timeoutExpires) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-032");
    REQUIREMENT("SVC-COMFLOWSPLITTER-033");
    COMMENT("At the tick count FAILURE goes upstream, the mode applies, then recovery SUCCESS");
    Svc::ComFlowSplitterTester tester;
    tester.timeoutExpires();
}

TEST(ComFlowSplitter, lateStatusAfterTimeout) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-033");
    REQUIREMENT("SVC-COMFLOWSPLITTER-019");
    COMMENT("The late status only moves the old output's state");
    {
        Svc::ComFlowSplitterTester tester;
        tester.lateStatusAfterTimeout(Fw::Success::SUCCESS);
    }
    {
        Svc::ComFlowSplitterTester tester;
        tester.lateStatusAfterTimeout(Fw::Success::FAILURE);
    }
}

TEST(ComFlowSplitter, lateSuccessPacesAgain) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-018");
    REQUIREMENT("SVC-COMFLOWSPLITTER-019");
    COMMENT("A timed-out output's late SUCCESS releases a held frame, or wakes a waiting upstream, when it paces");
    {
        Svc::ComFlowSplitterTester tester;
        tester.lateSuccessPacesAgain(true);
    }
    {
        Svc::ComFlowSplitterTester tester;
        tester.lateSuccessPacesAgain(false);
    }
}

TEST(ComFlowSplitter, missingReturnNeverTimesOut) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-034");
    REQUIREMENT("SVC-COMFLOWSPLITTER-056");
    COMMENT("Without a return no number of ticks times out; ReturnOverdue reports it once per frame");
    Svc::ComFlowSplitterTester tester;
    tester.missingReturnNeverTimesOut();
}

TEST(ComFlowSplitter, flushFromPacing) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-035");
    COMMENT("A PACING flushIn invokes flushOut once");
    Svc::ComFlowSplitterTester tester;
    tester.flushFromPacing();
}

TEST(ComFlowSplitter, flushFromOthers) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-036");
    COMMENT("Each ignored flushIn call, several before one dispatch included, increments FlushesIgnored");
    Svc::ComFlowSplitterTester tester;
    tester.flushFromOthers();
}

TEST(ComFlowSplitter, telemetryCounts) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-037");
    COMMENT("Each Table 1 channel is written on a tick and matches the frames sent");
    Svc::ComFlowSplitterTester tester;
    tester.telemetryCounts();
}

TEST(ComFlowSplitter, ping) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-038");
    COMMENT("pingIn is answered on pingOut with the same key");
    Svc::ComFlowSplitterTester tester;
    tester.ping();
}

TEST(ComFlowSplitter, randomized) {
    REQUIREMENT("SVC-COMFLOWSPLITTER-006");
    REQUIREMENT("SVC-COMFLOWSPLITTER-007");
    REQUIREMENT("SVC-COMFLOWSPLITTER-008");
    REQUIREMENT("SVC-COMFLOWSPLITTER-009");
    REQUIREMENT("SVC-COMFLOWSPLITTER-010");
    REQUIREMENT("SVC-COMFLOWSPLITTER-011");
    REQUIREMENT("SVC-COMFLOWSPLITTER-012");
    REQUIREMENT("SVC-COMFLOWSPLITTER-013");
    REQUIREMENT("SVC-COMFLOWSPLITTER-014");
    REQUIREMENT("SVC-COMFLOWSPLITTER-015");
    REQUIREMENT("SVC-COMFLOWSPLITTER-016");
    REQUIREMENT("SVC-COMFLOWSPLITTER-017");
    REQUIREMENT("SVC-COMFLOWSPLITTER-018");
    REQUIREMENT("SVC-COMFLOWSPLITTER-019");
    REQUIREMENT("SVC-COMFLOWSPLITTER-020");
    REQUIREMENT("SVC-COMFLOWSPLITTER-021");
    REQUIREMENT("SVC-COMFLOWSPLITTER-022");
    REQUIREMENT("SVC-COMFLOWSPLITTER-023");
    REQUIREMENT("SVC-COMFLOWSPLITTER-024");
    REQUIREMENT("SVC-COMFLOWSPLITTER-025");
    REQUIREMENT("SVC-COMFLOWSPLITTER-026");
    REQUIREMENT("SVC-COMFLOWSPLITTER-027");
    REQUIREMENT("SVC-COMFLOWSPLITTER-028");
    REQUIREMENT("SVC-COMFLOWSPLITTER-029");
    REQUIREMENT("SVC-COMFLOWSPLITTER-030");
    REQUIREMENT("SVC-COMFLOWSPLITTER-031");
    REQUIREMENT("SVC-COMFLOWSPLITTER-032");
    REQUIREMENT("SVC-COMFLOWSPLITTER-033");
    REQUIREMENT("SVC-COMFLOWSPLITTER-034");
    REQUIREMENT("SVC-COMFLOWSPLITTER-035");
    REQUIREMENT("SVC-COMFLOWSPLITTER-036");
    COMMENT("A rule-based run of frames, statuses, modes and ticks keeps every rule");
    const U32 numRulesToApply = 10000;
    Svc::ComFlowSplitterTester tester;
    tester.randomSetUp();

    Svc::ComFlowSplitterTester::Upstream__SendFrame ruleSendFrame;
    Svc::ComFlowSplitterTester::Adapter__Return ruleReturn;
    Svc::ComFlowSplitterTester::Adapter__Status ruleStatus;
    Svc::ComFlowSplitterTester::Adapter__Recover ruleRecover;
    Svc::ComFlowSplitterTester::Adapter__Spurious ruleSpurious;
    Svc::ComFlowSplitterTester::Command__SetMode ruleSetMode;
    Svc::ComFlowSplitterTester::Sched__Tick ruleTick;
    Svc::ComFlowSplitterTester::Sched__SetTimeout ruleSetTimeout;
    Svc::ComFlowSplitterTester::Flush__FlushIn ruleFlushIn;

    STest::Rule<Svc::ComFlowSplitterTester>* rules[] = {
        &ruleSendFrame, &ruleReturn, &ruleStatus,     &ruleRecover, &ruleSpurious,
        &ruleSetMode,   &ruleTick,   &ruleSetTimeout, &ruleFlushIn,
    };

    STest::RandomScenario<Svc::ComFlowSplitterTester> random("Random Rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<Svc::ComFlowSplitterTester> bounded("Bounded Random Rules Scenario", random,
                                                               numRulesToApply);
    const U32 numSteps = bounded.run(tester);
    printf("Ran %u steps.\n", numSteps);
    tester.checkRunReach();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
