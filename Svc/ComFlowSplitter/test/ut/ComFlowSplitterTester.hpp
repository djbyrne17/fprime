// ======================================================================
// \title  ComFlowSplitterTester.hpp
// \author djbyrne
// \brief  hpp file for ComFlowSplitter component test harness implementation class
//
// The tester plays both sides of the component. Upstream it is the framer: it sends one frame
// for each SUCCESS and checks the Communication Adapter Interface order (return, then status).
// Downstream it is one simulated adapter for each output, of one of three kinds (OutputKind).
// Each simulated adapter fails the test when it receives a frame while it is not ready, as
// ComStub asserts.
//
// The tests assume the default configuration (default/config/ComFlowSplitterCfg.fpp): four
// outputs and four modes.
// ======================================================================

#ifndef Svc_ComFlowSplitterTester_HPP
#define Svc_ComFlowSplitterTester_HPP

#include "Fw/Types/String.hpp"
#include "Svc/ComFlowSplitter/ComFlowSplitter.hpp"
#include "Svc/ComFlowSplitter/ComFlowSplitterGTestBase.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class ComFlowSplitterTester final : public ComFlowSplitterGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 200;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Queue depth supplied to the component instance under test: the smallest it accepts
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = ComFlowSplitter::MIN_QUEUE_DEPTH;

    //! Number of outputs
    static constexpr FwIndexType NUM_OUTPUTS = ComFlowSplitter::NUM_OUTPUTS;

    //! Largest frame the tester sends, in bytes
    static constexpr FwSizeType FRAME_MAX_SIZE = 64;

    //! Size of each buffer of the tester's copy pool, in bytes
    static constexpr FwSizeType POOL_BUFFER_SIZE = FRAME_MAX_SIZE;

    //! Number of buffers in the tester's copy pool: one for each output
    static constexpr FwIndexType POOL_BUFFERS = NUM_OUTPUTS;

    //! Bound on the dispatch loop: far more messages than one test step queues
    static constexpr FwSizeType DISPATCH_BOUND = 1000;

    //! How a simulated adapter answers a frame
    enum class OutputKind : U8 {
        SYNC,        //!< ComStub with a synchronous driver: returns and sends its status inside the send
        ASYNC,       //!< Returns and sends its status later, when the test says so
        RETURN_NOW,  //!< Returns inside the send and sends its status later (it frees the buffer first)
    };

    //! Number of OutputKind values. Keep it, the from_outDataOut_handler switch and the TestMain
    //! Values list in step with OutputKind
    static constexpr U8 NUM_KINDS = 3;

    //! How the tester's copy pool answers the next allocations
    enum class PoolMode : U8 {
        NORMAL,       //!< A free pool buffer of the requested size
        NULL_BUFFER,  //!< An invalid buffer: null data, size 0
        SHORT,        //!< A pool buffer one byte smaller than requested
        EMPTY,        //!< A pool buffer with non-null data and size 0
    };

    //! Ports of the component that a tester leaves unconnected
    struct Unconnected {
        bool dataReturnOut = false;
        bool comStatusOut = false;
        bool bufferAllocate = false;
        bool bufferDeallocate = false;
        bool flushOut = false;
        bool pingOut = false;
        bool outDataOut[NUM_OUTPUTS] = {};
    };

    //! What the tester sees upstream, in order
    enum class UpstreamCall : U8 {
        RETURN,   //!< dataReturnOut
        SUCCESS,  //!< comStatusOut SUCCESS
        FAILURE,  //!< comStatusOut FAILURE
    };

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object ComFlowSplitterTester with all ports connected; every output has kind
    //! `kind`
    explicit ComFlowSplitterTester(OutputKind kind = OutputKind::SYNC);

    //! Construct object ComFlowSplitterTester with some ports unconnected and the given queue
    //! depth
    ComFlowSplitterTester(OutputKind kind, const Unconnected& unconnected, FwSizeType queueDepth);

    //! Destroy object ComFlowSplitterTester
    ~ComFlowSplitterTester();

  public:
    // ----------------------------------------------------------------------
    // Tests (SDD section 7.1, in its order)
    // ----------------------------------------------------------------------

    void configureStoresTable(ComFlowSplitterCfg::ComFlowMode::T initialMode);
    void configureAssertsPacingCount();
    void configureAssertsInitialMode();
    static void configureAssertsPorts();
    void unconnectedBestEffort();
    void optionalPortsUnconnected();
    void configureOnce();
    static void configureAssertsQueueDepth();
    void startupSuccess();
    void nominalFrame();
    void holdUntilPacingReady();
    void copiesToReadyBestEffort();
    void copiesFilledBeforePacingSend();
    void offAndNotReadyGetNothing();
    void bestEffortDropsCounted();
    void copyAllocationFails();
    void noAllocatorNoCopies();
    void slowBestEffortNoStall();
    void returnDuringSend();
    void statusBeforeReturn();
    void pacingFailureAndRecovery();
    void bestEffortFailureStaysLocal();
    void statesTelemetry();
    void unexpectedStatus();
    void statusFromUnconnectedOutput();
    void returnWithNothingOutAsserts();
    void secondFrameAsserts();
    void badFrameAsserts();
    void statusQueueOverflow();
    void modeOnlyByCommand();
    void setModeIdle();
    void setModeHolding();
    void setModeOut();
    void setModeReplaceAndCancel();
    void setModeBurst();
    void setModeUndefined();
    void setModeWakesUpstream();
    void pacerBusyWithCopyAtModeChange();
    void timeoutConditions();
    void timeoutZeroWaits();
    void timeoutParamChange(bool belowCount);
    void timeoutCountResets();
    void timeoutExpires();
    void lateStatusAfterTimeout(Fw::Success::T late);
    void lateSuccessPacesAgain(bool frameHeld);
    void missingReturnNeverTimesOut();
    void fullQueueNoAssert();
    void flushFromPacing();
    void flushFromOthers();
    void telemetryCounts();
    void ping();

    //! Set up the rule-based run: random kinds, all outputs started
    void randomSetUp();

  public:
    // ----------------------------------------------------------------------
    // Rules for the randomized test (bodies in Rules/Rules.cpp)
    // ----------------------------------------------------------------------

    FW_RBT_DEFINE_RULE(ComFlowSplitterTester, Upstream, SendFrame);
    FW_RBT_DEFINE_RULE(ComFlowSplitterTester, Adapter, Return);
    FW_RBT_DEFINE_RULE(ComFlowSplitterTester, Adapter, Status);
    FW_RBT_DEFINE_RULE(ComFlowSplitterTester, Adapter, Recover);
    FW_RBT_DEFINE_RULE(ComFlowSplitterTester, Adapter, Spurious);
    FW_RBT_DEFINE_RULE(ComFlowSplitterTester, Command, SetMode);
    FW_RBT_DEFINE_RULE(ComFlowSplitterTester, Sched, Tick);
    FW_RBT_DEFINE_RULE(ComFlowSplitterTester, Sched, SetTimeout);
    FW_RBT_DEFINE_RULE(ComFlowSplitterTester, Flush, FlushIn);

  private:
    // ----------------------------------------------------------------------
    // Handler overrides
    // ----------------------------------------------------------------------

    //! The copy pool: answers per m_poolMode
    Fw::Buffer from_bufferAllocate_handler(FwIndexType portNum, FwSizeType size) override;

    //! The copy pool: frees a pool buffer, and fails the test on any other buffer
    void from_bufferDeallocate_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override;

    //! Upstream: checks that the status follows the return of its frame, or is a start-up or
    //! recovery SUCCESS
    void from_comStatusOut_handler(FwIndexType portNum, Fw::Success& condition) override;

    //! Upstream: checks that the frame out is returned once, as sent
    void from_dataReturnOut_handler(FwIndexType portNum,
                                    Fw::Buffer& data,
                                    const ComCfg::FrameContext& context) override;

    //! The simulated adapter of output `portNum`
    void from_outDataOut_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) override;

    //! Records ModeChanged in the shadow mode
    void logIn_ACTIVITY_HI_ModeChanged(const ComFlowSplitterCfg::ComFlowMode& oldMode,
                                       const ComFlowSplitterCfg::ComFlowMode& newMode,
                                       const ComFlowSplitter_ModeChangeTrigger& trigger) override;

    //! Records StatusTimeout for the shadow of the old PACING output
    void logIn_WARNING_HI_StatusTimeout(FwIndexType outputNum, U32 ticks) override;

    //! Records ReturnOverdue for the shadow of the frame out
    void logIn_WARNING_HI_ReturnOverdue(FwIndexType outputNum, U32 ticks) override;

    // ----------------------------------------------------------------------
    // Helper functions: setup
    // ----------------------------------------------------------------------

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

    //! Connect every port except those in `unconnected`
    void connectPortsExcept(const Unconnected& unconnected);

    //! The table of the directed tests. Output 3 is never PACING; MODE_1 and MODE_3 share PACING
    //! output 1. The randomized test draws its own table (randomSetUp)
    static ComFlowSplitter_ModeTable testTable();

    //! The PACING output of `mode` in m_table
    FwIndexType pacerOf(ComFlowSplitterCfg::ComFlowMode::T mode) const;

    //! The role of output `outputNum` in `mode` in m_table
    ComFlowSplitter_OutputRole::T roleOf(ComFlowSplitterCfg::ComFlowMode::T mode, FwIndexType outputNum) const;

    //! A fresh tester with `unconnected` dies in configure()
    static void assertConfigureDies(const Unconnected& unconnected);

    //! Death-test pattern for an assert in ComFlowSplitter.cpp
    static Fw::String assertPattern();

    //! Configure the component with m_table and `mode`, and record it in the shadow
    void configure(ComFlowSplitterCfg::ComFlowMode::T mode);

    //! Configure with `mode`, then startAll()
    void setUp(ComFlowSplitterCfg::ComFlowMode::T mode);

    //! Send the start-up SUCCESS of every connected output, and dispatch
    void startAll();

    //! Set the kind of output `outputNum`
    void setKind(FwIndexType outputNum, OutputKind kind);

    //! The kind for a PACING output that must keep the frame out: ASYNC when the tester's kind
    //! is SYNC, otherwise the tester's kind
    OutputKind holdingKind() const;

    // ----------------------------------------------------------------------
    // Helper functions: stimulus
    // ----------------------------------------------------------------------

    //! Dispatch every message, including those queued while dispatching
    void dispatchAll();

    //! Invoke dataIn and dispatch (for death tests)
    void dataInAndDispatch(Fw::Buffer& frame, const ComCfg::FrameContext& context);

    //! Invoke outDataReturnIn and dispatch (for death tests)
    void returnAndDispatch(FwIndexType outputNum, Fw::Buffer& data, const ComCfg::FrameContext& context);

    //! Invoke outComStatusIn and dispatch (for death tests)
    void statusAndDispatch(FwIndexType outputNum, Fw::Success& condition);

    //! Invoke pingIn and dispatch (for death tests)
    void pingAndDispatch(U32 key);

    //! Upstream: fill a new frame of random size and bytes, and invoke dataIn (no dispatch)
    void invokeFrame();

    //! Upstream: invokeFrame() and dispatchAll()
    void sendFrame();

    //! Output `outputNum` returns what it holds (no dispatch)
    void invokeReturn(FwIndexType outputNum);

    //! Output `outputNum` sends `status` (no dispatch)
    void invokeStatus(FwIndexType outputNum, Fw::Success::T status);

    //! Output `outputNum` returns what it holds and sends `status`, as its kind still owes,
    //! then dispatchAll(). A SYNC output answered inside the send already, with the status
    //! set by setNextStatus()
    void finish(FwIndexType outputNum, Fw::Success::T status = Fw::Success::SUCCESS);

    //! The status a SYNC output sends inside its next send
    void setNextStatus(FwIndexType outputNum, Fw::Success::T status);

    //! Send SET_MODE with `mode` (no dispatch), and check the immediate OK response
    void invokeSetMode(ComFlowSplitterCfg::ComFlowMode::T mode);

    //! invokeSetMode() and dispatchAll()
    void setMode(ComFlowSplitterCfg::ComFlowMode::T mode);

    //! Set STATUS_TIMEOUT_TICKS to `ticks`
    void setTimeout(U32 ticks);

    //! Invoke schedIn `count` times, dispatching each
    void tick(U32 count = 1);

    //! A frame out on RETURN_NOW output 0, returned, with MODE_1 pending: SDD Table 5 holds
    void startTimeoutWait(U32 ticks);

    // ----------------------------------------------------------------------
    // Helper functions: checks
    // ----------------------------------------------------------------------

    //! Output `outputNum` received the original frame last
    void assertGotOriginal(FwIndexType outputNum) const;

    //! Output `outputNum` received a copy last, with the frame's bytes and context
    void assertGotCopy(FwIndexType outputNum) const;

    //! Number of frames and copies output `outputNum` received
    U32 received(FwIndexType outputNum) const;

    //! The upstream calls seen since the last clearUpstream() are `calls`
    template <FwSizeType N>
    void assertUpstream(const UpstreamCall (&calls)[N]) const {
        this->assertUpstreamCalls(calls, N);
    }

    //! No upstream call since the last clearUpstream()
    void assertNoUpstream() const;

    //! The upstream calls seen since the last clearUpstream() are the `count` entries of `calls`
    void assertUpstreamCalls(const UpstreamCall* calls, FwSizeType count) const;

    //! Forget the upstream calls seen
    void clearUpstream();

    //! The component's state of output `outputNum`
    ComFlowSplitter_OutputState::T stateOf(FwIndexType outputNum) const;

    //! Pool buffers allocated and not yet deallocated
    FwIndexType poolInUse() const;

    //! The shadow's expected state of output `outputNum` (SDD Table 3), from the adapters' view
    ComFlowSplitter_OutputState::T expectedState(FwIndexType outputNum) const;

    //! The rule-based invariants: output states, pool use, no missed SUCCESS and no stuck frame
    void checkInvariants() const;

    //! Compare the last Mode, States and FramesSent written with the shadow. Call after a tick
    void checkTelemetry();

    //! True while the shadow says the status timeout counts (SDD Table 5)
    bool shadowTimeoutCounts() const;

    //! True while the shadow has a frame out: delivered, and its return or status still to come
    bool shadowFrameOut() const;

  public:
    //! After the rule-based run: the run reached frames, mode changes and, when a PACING output
    //! can keep a frame out, status timeouts
    void checkRunReach() const;

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! A simulated adapter
    struct Adapter {
        OutputKind kind = OutputKind::SYNC;                //!< How it answers a frame
        bool connected = true;                             //!< Its outDataOut is connected
        bool ready = false;                                //!< Its last status was SUCCESS and it holds nothing
        bool owesReturn = false;                           //!< It holds a frame or copy to return
        bool owesStatus = false;                           //!< It owes the status of its last frame or copy
        bool timedOut = false;                             //!< The component timed out its status
        bool mutateOnSend = false;                         //!< It changes the first byte of each frame it gets
        bool lastWasOriginal = false;                      //!< Its last frame was the original
        bool lastBytesMatch = false;                       //!< Its last frame had the bytes sent upstream
        bool lastContextMatch = false;                     //!< Its last frame had the context sent upstream
        Fw::Success::T nextStatus = Fw::Success::SUCCESS;  //!< A SYNC adapter's next status
        Fw::Buffer buffer;                                 //!< What it holds
        ComCfg::FrameContext context;                      //!< The context of what it holds
        U32 received = 0;                                  //!< Frames and copies received
    };

    //! The component under test
    ComFlowSplitter component;

    //! The simulated adapters
    Adapter m_adapters[NUM_OUTPUTS];

    //! The tester's kind
    OutputKind m_kind;

    //! The ports left unconnected
    Unconnected m_unconnected;

    //! The frame storage
    U8 m_frameData[FRAME_MAX_SIZE] = {};

    //! The frame bytes as sent upstream, before any adapter changes them
    U8 m_frameSnapshot[FRAME_MAX_SIZE] = {};

    //! The frame sent upstream
    Fw::Buffer m_frame;

    //! The context sent upstream
    ComCfg::FrameContext m_frameContext;

    //! The mode table the component is configured with
    ComFlowSplitter_ModeTable m_table;

    //! The copy pool
    U8 m_pool[POOL_BUFFERS][POOL_BUFFER_SIZE] = {};

    //! Whether each pool buffer is allocated
    bool m_poolUsed[POOL_BUFFERS] = {};

    //! How the pool answers
    PoolMode m_poolMode = PoolMode::NORMAL;

    //! Output i must still get a copy of the frame just sent
    bool m_copyOwed[NUM_OUTPUTS] = {};

    //! The last Mode written
    ComFlowSplitterCfg::ComFlowMode::T m_tlmMode = ComFlowSplitterCfg::ComFlowMode::MODE_0;

    //! The last States written
    ComFlowSplitter_OutputStates m_tlmStates;

    //! The last FramesSent written
    ComFlowSplitter_OutputCounts m_tlmFramesSent;

    //! Upstream may send a frame: it has a SUCCESS for which it sent nothing
    bool m_canSend = false;

    //! Upstream has a frame out that is not returned
    bool m_frameUnreturned = false;

    //! Upstream had its frame returned and waits for its status
    bool m_upstreamAwaitsStatus = false;

    //! The frame out was delivered to an output
    bool m_frameDelivered = false;

    //! The output that received the original of the frame out
    FwIndexType m_framePacer = 0;

    //! Upstream calls seen, in order
    UpstreamCall m_upstream[MAX_HISTORY_SIZE] = {};

    //! Number of entries in m_upstream
    FwSizeType m_upstreamCount = 0;

    //! The shadow mode in effect
    ComFlowSplitterCfg::ComFlowMode::T m_shadowMode = ComFlowSplitterCfg::ComFlowMode::MODE_0;

    //! The shadow pending mode (valid when m_shadowPending)
    ComFlowSplitterCfg::ComFlowMode::T m_shadowPendingMode = ComFlowSplitterCfg::ComFlowMode::MODE_0;

    //! A mode is pending in the shadow
    bool m_shadowPending = false;

    //! The mode of the last SET_MODE
    ComFlowSplitterCfg::ComFlowMode::T m_lastCommanded = ComFlowSplitterCfg::ComFlowMode::MODE_0;

    //! The value of STATUS_TIMEOUT_TICKS
    U32 m_timeoutParam = 0;

    //! Shadow count of ticks toward the status timeout
    U32 m_shadowTicks = 0;

    //! StatusTimeout events seen
    U32 m_timeouts = 0;

    //! Shadow count of ticks the frame out waited for its return
    U32 m_shadowReturnTicks = 0;

    //! ReturnOverdue was seen for the frame out
    bool m_shadowOverdue = false;

    //! ReturnOverdue events seen
    U32 m_returnOverdues = 0;

    //! Frames delivered to an output
    U32 m_framesDelivered = 0;

    //! ModeChanged events seen, by trigger
    U32 m_modeChanges[ComFlowSplitter_ModeChangeTrigger::NUM_CONSTANTS] = {};

    //! The command sequence number of the next command
    U32 m_cmdSeq = 0;
};

}  // namespace Svc

#endif
