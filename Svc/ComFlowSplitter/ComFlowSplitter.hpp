// ======================================================================
// \title  ComFlowSplitter.hpp
// \author djbyrne
// \brief  hpp file for ComFlowSplitter component implementation class
// ======================================================================

#ifndef Svc_ComFlowSplitter_HPP
#define Svc_ComFlowSplitter_HPP

#include <atomic>

#include "Svc/ComFlowSplitter/ComFlowSplitterComponentAc.hpp"
#include "Svc/ComFlowSplitter/ComFlowSplitter_ModeTableArrayAc.hpp"
#include "Svc/ComFlowSplitter/FppConstantsAc.hpp"
#include "config/FppConstantsAc.hpp"

namespace Svc {

class ComFlowSplitter final : public ComFlowSplitterComponentBase {
    friend class ComFlowSplitterTester;

  public:
    //! Number of outputs (Svc.ComFlowSplitterCfg.NumOutputs)
    static constexpr FwIndexType NUM_OUTPUTS = static_cast<FwIndexType>(ComFlowSplitterCfg::NumOutputs);

    //! Number of modes (Svc.ComFlowSplitterCfg.NumModes)
    static constexpr FwSizeType NUM_MODES = static_cast<FwSizeType>(ComFlowSplitterCfg::NumModes);

    //! Smallest queue depth configure() accepts (Svc.ComFlowSplitter.MinQueueDepth)
    static constexpr FwSizeType MIN_QUEUE_DEPTH = static_cast<FwSizeType>(ComFlowSplitter_MinQueueDepth);

    //! Most statuses queued for one output (Svc.ComFlowSplitter.MaxQueuedStatuses)
    static constexpr U32 MAX_QUEUED_STATUSES = static_cast<U32>(ComFlowSplitter_MaxQueuedStatuses);

  private:
    //! Where the frame received on dataIn is
    enum class FlowState : U8 {
        IDLE,     //!< No frame
        HOLDING,  //!< A frame is held and sent nowhere: the PACING output is not ready
        OUT,      //!< The frame is out: the PACING output's return or status is still to come
    };

  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct ComFlowSplitter object
    explicit ComFlowSplitter(const char* const compName  //!< The component name
    );

    //! Destroy ComFlowSplitter object
    ~ComFlowSplitter();

    //! Component instances are constructed once by the topology and never copied
    ComFlowSplitter(const ComFlowSplitter&) = delete;
    ComFlowSplitter& operator=(const ComFlowSplitter&) = delete;
    ComFlowSplitter(ComFlowSplitter&&) = delete;
    ComFlowSplitter& operator=(ComFlowSplitter&&) = delete;

    //! Store the mode table and the initial mode. Call once, after the ports are connected and
    //! the queue is created (not in a configComponents phase, which runs before the connections).
    //! Asserts unless each row has exactly one PACING output, the ComFlowMode values are 0 to
    //! NUM_MODES - 1, the initial mode is a ComFlowMode constant, the queue holds MIN_QUEUE_DEPTH
    //! messages, and each required port is connected (SDD Table 4)
    void configure(const ComFlowSplitter_ModeTable& table,             //!< The role of each output in each mode
                   const ComFlowSplitterCfg::ComFlowMode& initialMode  //!< The mode in effect at start-up
    );

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for dataIn
    //!
    //! Frame to send, from the framer above
    void dataIn_handler(FwIndexType portNum,  //!< The port number
                        Fw::Buffer& data,
                        const ComCfg::FrameContext& context) override;

    //! Handler implementation for flushIn
    //!
    //! A flush request from the output, for example an adapter's flush output or a rate group
    void flushIn_handler(FwIndexType portNum,  //!< The port number
                         U32 context           //!< The call order
                         ) override;

    //! Handler implementation for outComStatusIn
    //!
    //! The adapter's comStatusOut. A status beyond MAX_QUEUED_STATUSES queued for its output is
    //! dropped and counted
    void outComStatusIn_handler(FwIndexType portNum,    //!< The port number
                                Fw::Success& condition  //!< Condition success/failure
                                ) override;

    //! Handler implementation for outDataReturnIn
    //!
    //! The adapter's dataReturnOut
    void outDataReturnIn_handler(FwIndexType portNum,  //!< The port number
                                 Fw::Buffer& data,
                                 const ComCfg::FrameContext& context) override;

    //! Handler implementation for pingIn
    void pingIn_handler(FwIndexType portNum,  //!< The port number
                        U32 key               //!< Value to return to pinger
                        ) override;

    //! Handler implementation for schedIn
    //!
    //! Rate group tick for the status timeout and the telemetry
    void schedIn_handler(FwIndexType portNum,  //!< The port number
                         U32 context           //!< The call order
                         ) override;

    // ----------------------------------------------------------------------
    // Handler implementations for internal interfaces
    // ----------------------------------------------------------------------

    //! Performs the outComStatusIn work on the component thread
    void statusInternal_internalInterfaceHandler(FwIndexType outputNum, const Fw::Success& status) override;

    //! Performs the flushIn work on the component thread
    void flushInternal_internalInterfaceHandler(FwIndexType outputNum) override;

    //! Performs the schedIn work on the component thread
    void schedInternal_internalInterfaceHandler() override;

    //! Applies the last commanded mode on the component thread
    void setModeInternal_internalInterfaceHandler() override;

    // ----------------------------------------------------------------------
    // Overflow hooks for internal interfaces: each runs in the caller's thread on a full queue
    // ----------------------------------------------------------------------

    //! Counts the dropped status
    void statusInternal_overflowHook(FwIndexType outputNum, const Fw::Success& status) override;

    //! Clears the queued flag; the calls stay counted for the next flushIn
    void flushInternal_overflowHook(FwIndexType outputNum) override;

    //! Clears the queued flag; the next schedIn queues again
    void schedInternal_overflowHook() override;

    //! Clears the queued flag and marks the SET_MODE in progress as not queued
    void setModeInternal_overflowHook() override;

    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command SET_MODE
    void SET_MODE_cmdHandler(FwOpcodeType opCode,                         //!< The opcode
                             U32 cmdSeq,                                  //!< The command sequence number
                             const ComFlowSplitterCfg::ComFlowMode& mode  //!< The new mode
                             ) override;

    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! The role of output `outputNum` in mode `mode`
    ComFlowSplitter_OutputRole role(ComFlowSplitterCfg::ComFlowMode::T mode, FwIndexType outputNum) const;

    //! The PACING output of mode `mode`
    FwIndexType pacingOutput(ComFlowSplitterCfg::ComFlowMode::T mode) const;

    //! Send the frame held to the PACING output of the mode in effect and its copies to the
    //! ready BEST_EFFORT outputs. The PACING output must be READY
    void fanOut();

    //! Take a copy of the frame held for BEST_EFFORT output `outputNum` into m_copies, or count
    //! the drop. Returns true when the output gets a copy of this frame
    bool takeCopy(FwIndexType outputNum);

    //! Mark output `outputNum` BUSY with one return and one status to come, and count the send
    void markSent(FwIndexType outputNum);

    //! Output `outputNum` has its return and its status: move it to READY or NOT_READY, and
    //! complete the frame out when it is its PACING output
    void resolveOutput(FwIndexType outputNum, Fw::Success::T status);

    //! Output `outputNum` became READY: release a held frame or wake a waiting upstream when it
    //! is the PACING output of the mode in effect
    void outputReady(FwIndexType outputNum);

    //! End the frame out after `status` went upstream, and apply a pending mode with `trigger`
    void completeFrame(Fw::Success::T status, ComFlowSplitter_ModeChangeTrigger::T trigger);

    //! Apply mode `mode` (no frame out). Releases a held frame or wakes a waiting upstream when
    //! the new PACING output is ready
    void applyMode(ComFlowSplitterCfg::ComFlowMode::T mode, ComFlowSplitter_ModeChangeTrigger::T trigger);

    //! True while the status timeout counts ticks (SDD Table 5)
    bool timeoutCounting() const;

    //! Expire the status timeout of `ticks` ticks
    void expireTimeout(U32 ticks);

    //! Count and report a status that SDD Table 3 does not allow
    void unexpectedStatus(FwIndexType outputNum, Fw::Success::T status);

    //! Reset the timeout tick count when SDD Table 5 no longer holds
    void resetTimeoutUnlessCounting();

    //! Count a tick toward ReturnOverdue while the PACING output has not returned the frame out
    void checkReturnOverdue(U32 timeoutTicks);

    //! Write the telemetry channels (each is written on change)
    void writeTelemetry();

  private:
    // ----------------------------------------------------------------------
    // Member variables: configuration
    // ----------------------------------------------------------------------

    //! The role of each output in each mode, from configure()
    ComFlowSplitter_ModeTable m_table;

    //! The PACING output of each mode, from the table
    FwIndexType m_pacing[NUM_MODES];

    //! configure() has run
    bool m_configured;

    // ----------------------------------------------------------------------
    // Member variables: modes and the frame (component thread only)
    // ----------------------------------------------------------------------

    //! The mode in effect
    ComFlowSplitterCfg::ComFlowMode::T m_mode;

    //! A commanded mode that waits for the frame out to complete (valid when m_modePending)
    ComFlowSplitterCfg::ComFlowMode::T m_pendingMode;

    //! A commanded mode waits for the frame out
    bool m_modePending;

    //! Where the frame received on dataIn is
    FlowState m_flow;

    //! The frame held or out, as received on dataIn
    Fw::Buffer m_frame;

    //! The context of m_frame, as received on dataIn
    ComCfg::FrameContext m_context;

    //! The PACING output of the frame out
    FwIndexType m_pacer;

    //! The PACING output returned the frame out
    bool m_pacerReturned;

    //! Upstream waits for a start-up or recovery SUCCESS
    bool m_upstreamWaiting;

    //! Ticks counted toward STATUS_TIMEOUT_TICKS
    U32 m_timeoutTicks;

    //! Ticks the frame out has waited for its return
    U32 m_returnTicks;

    //! ReturnOverdue was emitted for the frame out
    bool m_returnOverdue;

    // ----------------------------------------------------------------------
    // Member variables: outputs (component thread only)
    // ----------------------------------------------------------------------

    //! The state of each output (SDD Table 3)
    ComFlowSplitter_OutputState::T m_states[NUM_OUTPUTS];

    //! Output i still owes the return of the frame or copy sent to it
    bool m_awaitReturn[NUM_OUTPUTS];

    //! Output i still owes the status of the frame or copy sent to it
    bool m_awaitStatus[NUM_OUTPUTS];

    //! The status output i sent before its return (valid while m_awaitReturn and not
    //! m_awaitStatus)
    Fw::Success::T m_earlyStatus[NUM_OUTPUTS];

    //! The copy out to output i, if any (invalid when none)
    Fw::Buffer m_copies[NUM_OUTPUTS];

    //! Frames and copies sent to each output
    U32 m_framesSent[NUM_OUTPUTS];

    //! Frames not sent to each BEST_EFFORT output
    U32 m_framesDropped[NUM_OUTPUTS];

    //! flushIn calls from each output not passed to flushOut
    U32 m_flushesIgnored[NUM_OUTPUTS];

    //! Statuses from each output that SDD Table 3 does not allow
    U32 m_unexpectedStatuses[NUM_OUTPUTS];

    // ----------------------------------------------------------------------
    // Member variables: shared with the callers of the sync inputs and the hook
    // ----------------------------------------------------------------------

    //! The mode of the last SET_MODE
    std::atomic<ComFlowSplitterCfg::ComFlowMode::T> m_requestedMode;

    //! True while a setModeInternal message is on the queue
    std::atomic<bool> m_setModeQueued;

    //! True while a schedInternal message is on the queue
    std::atomic<bool> m_schedQueued;

    //! True while a flushInternal(i) message is on the queue
    std::atomic<bool> m_flushQueued[NUM_OUTPUTS];

    //! flushIn calls from output i not yet handled on the thread
    std::atomic<U32> m_flushCalls[NUM_OUTPUTS];

    //! Statuses from output i queued and not yet handled on the thread
    std::atomic<U32> m_statusesQueued[NUM_OUTPUTS];

    //! Statuses dropped: over MAX_QUEUED_STATUSES, or by the statusInternal overflow hook
    std::atomic<U32> m_statusesDropped;

    //! The setModeInternal invoke of the SET_MODE in progress found the queue full. One flag for
    //! all callers: SET_MODE runs on the one command dispatcher thread
    std::atomic<bool> m_setModeOverflow;
};

}  // namespace Svc

#endif
