// ======================================================================
// \title  Rules.cpp
// \author djbyrne
// \brief  Rule implementations for the ComFlowSplitter randomized test
//
// Each rule acts as one party: the framer upstream, one simulated adapter, the ground (SET_MODE
// and the parameter) or the rate group. The tester's handlers check the protocol on every call
// (one frame for each SUCCESS, return before status, frames only to ready adapters, roles of
// the mode in effect), and checkInvariants() compares the component with the shadow after each
// rule.
// ======================================================================

#include "STest/Pick/Pick.hpp"
#include "Svc/ComFlowSplitter/test/ut/ComFlowSplitterTester.hpp"

namespace Svc {

namespace {

//! Pick one of the outputs whose flag in `candidates` is set; there must be one
FwIndexType pickOutput(const bool (&candidates)[ComFlowSplitterTester::NUM_OUTPUTS]) {
    U32 count = 0;
    for (FwIndexType i = 0; i < ComFlowSplitterTester::NUM_OUTPUTS; i++) {
        count += candidates[i] ? 1U : 0U;
    }
    FW_ASSERT(count > 0);
    U32 pick = STest::Pick::lowerUpper(0, count - 1);
    for (FwIndexType i = 0; i < ComFlowSplitterTester::NUM_OUTPUTS; i++) {
        if (candidates[i]) {
            if (pick == 0) {
                return i;
            }
            pick--;
        }
    }
    return 0;
}

//! SUCCESS most of the time, so that frames keep flowing
Fw::Success::T pickStatus() {
    return (STest::Pick::lowerUpper(0, 9) == 0) ? Fw::Success::FAILURE : Fw::Success::SUCCESS;
}

}  // namespace

// ----------------------------------------------------------------------
// Upstream.SendFrame
// ----------------------------------------------------------------------

bool ComFlowSplitterTester::Upstream__SendFrame__precondition() const {
    return this->m_canSend;
}

void ComFlowSplitterTester::Upstream__SendFrame__action() {
    this->clearHistory();
    this->clearUpstream();
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        if (this->m_adapters[i].kind == OutputKind::SYNC) {
            this->m_adapters[i].nextStatus = pickStatus();
        }
    }
    this->sendFrame();
    this->checkInvariants();
}

// ----------------------------------------------------------------------
// Adapter.Return
// ----------------------------------------------------------------------

bool ComFlowSplitterTester::Adapter__Return__precondition() const {
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        if (this->m_adapters[i].owesReturn) {
            return true;
        }
    }
    return false;
}

void ComFlowSplitterTester::Adapter__Return__action() {
    this->clearHistory();
    this->clearUpstream();
    bool candidates[NUM_OUTPUTS] = {};
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        candidates[i] = this->m_adapters[i].owesReturn;
    }
    this->invokeReturn(pickOutput(candidates));
    this->dispatchAll();
    this->checkInvariants();
}

// ----------------------------------------------------------------------
// Adapter.Status
// ----------------------------------------------------------------------

bool ComFlowSplitterTester::Adapter__Status__precondition() const {
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        if (this->m_adapters[i].owesStatus) {
            return true;
        }
    }
    return false;
}

void ComFlowSplitterTester::Adapter__Status__action() {
    this->clearHistory();
    this->clearUpstream();
    bool candidates[NUM_OUTPUTS] = {};
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        candidates[i] = this->m_adapters[i].owesStatus;
    }
    this->invokeStatus(pickOutput(candidates), pickStatus());
    this->dispatchAll();
    this->checkInvariants();
}

// ----------------------------------------------------------------------
// Adapter.Recover: a start-up or recovery SUCCESS
// ----------------------------------------------------------------------

bool ComFlowSplitterTester::Adapter__Recover__precondition() const {
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        const Adapter& adapter = this->m_adapters[i];
        if (!adapter.ready && !adapter.owesReturn && !adapter.owesStatus) {
            return true;
        }
    }
    return false;
}

void ComFlowSplitterTester::Adapter__Recover__action() {
    this->clearHistory();
    this->clearUpstream();
    bool candidates[NUM_OUTPUTS] = {};
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        const Adapter& adapter = this->m_adapters[i];
        candidates[i] = !adapter.ready && !adapter.owesReturn && !adapter.owesStatus;
    }
    this->invokeStatus(pickOutput(candidates), Fw::Success::SUCCESS);
    this->dispatchAll();
    ASSERT_EVENTS_UnexpectedStatus_SIZE(0);
    this->checkInvariants();
}

// ----------------------------------------------------------------------
// Adapter.Spurious: a status that SDD Table 3 does not allow
// ----------------------------------------------------------------------

bool ComFlowSplitterTester::Adapter__Spurious__precondition() const {
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        const Adapter& adapter = this->m_adapters[i];
        if (!adapter.owesReturn && !adapter.owesStatus) {
            return true;
        }
    }
    return false;
}

void ComFlowSplitterTester::Adapter__Spurious__action() {
    this->clearHistory();
    this->clearUpstream();
    bool candidates[NUM_OUTPUTS] = {};
    for (FwIndexType i = 0; i < NUM_OUTPUTS; i++) {
        const Adapter& adapter = this->m_adapters[i];
        candidates[i] = !adapter.owesReturn && !adapter.owesStatus;
    }
    const FwIndexType outputNum = pickOutput(candidates);
    // A READY output may send either status; a NOT_READY one only FAILURE (SUCCESS is a start)
    const Fw::Success::T status = (this->m_adapters[outputNum].ready && (STest::Pick::lowerUpper(0, 1) == 1))
                                      ? Fw::Success::SUCCESS
                                      : Fw::Success::FAILURE;
    const U32 before = this->component.m_unexpectedStatuses[outputNum];
    const ComFlowSplitter_OutputState::T state = this->stateOf(outputNum);
    this->invokeStatus(outputNum, status);
    this->dispatchAll();
    ASSERT_EQ(this->component.m_unexpectedStatuses[outputNum], before + 1);
    ASSERT_EQ(this->stateOf(outputNum), state);
    this->assertUpstream(nullptr, 0);
    this->checkInvariants();
}

// ----------------------------------------------------------------------
// Command.SetMode
// ----------------------------------------------------------------------

bool ComFlowSplitterTester::Command__SetMode__precondition() const {
    return true;
}

void ComFlowSplitterTester::Command__SetMode__action() {
    this->clearHistory();
    this->clearUpstream();
    const ComFlowSplitterCfg::ComFlowMode::T mode = static_cast<ComFlowSplitterCfg::ComFlowMode::T>(
        STest::Pick::lowerUpper(0, ComFlowSplitterCfg::ComFlowMode::NUM_CONSTANTS - 1));
    this->setMode(mode);
    ASSERT_EVENTS_ModeCommanded_SIZE(1);
    ASSERT_EVENTS_ModeCommanded(0, mode);
    this->checkInvariants();
}

// ----------------------------------------------------------------------
// Sched.Tick
// ----------------------------------------------------------------------

bool ComFlowSplitterTester::Sched__Tick__precondition() const {
    return true;
}

void ComFlowSplitterTester::Sched__Tick__action() {
    this->clearHistory();
    this->clearUpstream();
    this->tick();
    this->checkTelemetry();
    this->checkInvariants();
}

// ----------------------------------------------------------------------
// Sched.SetTimeout
// ----------------------------------------------------------------------

bool ComFlowSplitterTester::Sched__SetTimeout__precondition() const {
    return true;
}

void ComFlowSplitterTester::Sched__SetTimeout__action() {
    this->clearHistory();
    this->clearUpstream();
    this->setTimeout(STest::Pick::lowerUpper(0, 4));
    this->checkInvariants();
}

// ----------------------------------------------------------------------
// Flush.FlushIn
// ----------------------------------------------------------------------

bool ComFlowSplitterTester::Flush__FlushIn__precondition() const {
    return true;
}

void ComFlowSplitterTester::Flush__FlushIn__action() {
    this->clearHistory();
    this->clearUpstream();
    const FwIndexType outputNum =
        static_cast<FwIndexType>(STest::Pick::lowerUpper(0, static_cast<U32>(NUM_OUTPUTS - 1)));
    const U32 before = this->component.m_flushesIgnored[outputNum];
    this->invoke_to_flushIn(outputNum, 0);
    this->dispatchAll();
    if (outputNum == pacerOf(this->m_shadowMode)) {
        ASSERT_from_flushOut_SIZE(1);
        ASSERT_EQ(this->component.m_flushesIgnored[outputNum], before);
    } else {
        ASSERT_from_flushOut_SIZE(0);
        ASSERT_EQ(this->component.m_flushesIgnored[outputNum], before + 1);
    }
    this->checkInvariants();
}

}  // namespace Svc
