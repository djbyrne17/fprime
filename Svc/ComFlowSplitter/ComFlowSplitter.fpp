module Svc {
    @ Sends one framed outbound stream to one or more communication adapters. A commanded
    @ mode selects the adapters and the one adapter that paces the stream
    active component ComFlowSplitter {

        @ The smallest queue depth an instance accepts: one frame; for each output one return,
        @ two statuses (the most outComStatusIn queues) and one flush; one tick, one mode change
        @ and one ping
        constant MinQueueDepth = 4 + 4 * ComFlowSplitterCfg.NumOutputs

        @ The most statuses queued for one output: a frame's FAILURE and the recovery SUCCESS
        constant MaxQueuedStatuses = 2

        @ Role of one output in one mode
        enum OutputRole: U8 {
            OFF @< The output gets no frames
            BEST_EFFORT @< The output gets a copy of each frame when it is ready
            PACING @< The output gets each frame, and its status goes upstream
        }

        @ Roles of all outputs in one mode
        array ModeRow = [ComFlowSplitterCfg.NumOutputs] OutputRole

        @ The mode table: one row for each mode, indexed by the mode
        array ModeTable = [ComFlowSplitterCfg.NumModes] ModeRow

        @ State of one output
        enum OutputState: U8 {
            NOT_READY @< Waiting for a start-up or recovery SUCCESS
            READY @< Ready for a frame
            BUSY @< A frame or copy is out: its return or status is still to come
            TIMED_OUT @< The status timeout expired: the late status is still to come
        }

        @ States of all outputs
        array OutputStates = [ComFlowSplitterCfg.NumOutputs] OutputState

        @ One counter for each output
        array OutputCounts = [ComFlowSplitterCfg.NumOutputs] U32

        @ What applied a mode change
        enum ModeChangeTrigger: U8 {
            COMMAND @< SET_MODE, with no frame out
            FRAME_COMPLETE @< The frame that was out completed
            STATUS_TIMEOUT @< The status timeout expired
        }

        # ----------------------------------------------------------------------
        # Upstream: the transmit side of Svc.Com
        # ----------------------------------------------------------------------

        @ Frame to send, from the framer above
        async input port dataIn: Svc.ComDataWithContext

        @ Returns the frame received on dataIn, when the pacing output returns it
        output port dataReturnOut: Svc.ComDataWithContext

        @ Status of the pacing output, and the start-up and recovery SUCCESS
        output port comStatusOut: Fw.SuccessCondition

        # ----------------------------------------------------------------------
        # Downstream: one entry for each output; the same index is the same adapter
        # ----------------------------------------------------------------------

        @ Frame or copy to the adapter's dataIn
        output port outDataOut: [ComFlowSplitterCfg.NumOutputs] Svc.ComDataWithContext

        @ The adapter's dataReturnOut
        async input port outDataReturnIn: [ComFlowSplitterCfg.NumOutputs] Svc.ComDataWithContext

        @ The adapter's comStatusOut. A status beyond MaxQueuedStatuses queued for its output
        @ is dropped and counted
        sync input port outComStatusIn: [ComFlowSplitterCfg.NumOutputs] Fw.SuccessCondition

        @ Performs the outComStatusIn work on the component thread
        internal port statusInternal(outputNum: FwIndexType, status: Fw.Success) hook

        @ A flush request from the output, for example an adapter's flush output or a rate group
        sync input port flushIn: [ComFlowSplitterCfg.NumOutputs] Svc.Sched

        @ Performs the flushIn work on the component thread
        internal port flushInternal(outputNum: FwIndexType) hook

        @ Flush request upstream, for example to ComAggregator's timeout
        output port flushOut: Svc.Sched

        # ----------------------------------------------------------------------
        # Copies for the best-effort outputs
        # ----------------------------------------------------------------------

        @ Allocates the buffer for a copy
        output port bufferAllocate: Fw.BufferGet

        @ Deallocates a copy that an output returned
        output port bufferDeallocate: Fw.BufferSend

        # ----------------------------------------------------------------------
        # Scheduling and health
        # ----------------------------------------------------------------------

        @ Rate group tick for the status timeout and the telemetry
        sync input port schedIn: Svc.Sched

        @ Performs the schedIn work on the component thread
        internal port schedInternal hook

        @ Ping in
        async input port pingIn: Svc.Ping drop

        @ Ping out
        output port pingOut: Svc.Ping

        # ----------------------------------------------------------------------
        # Commands
        # ----------------------------------------------------------------------

        @ Sets the mode. With no frame out the mode applies at once; otherwise when the
        @ frame completes. A later SET_MODE replaces a mode not yet applied. Sync on purpose:
        @ a burst of commands queues at most one setModeInternal, so MinQueueDepth holds
        sync command SET_MODE(
            mode: ComFlowSplitterCfg.ComFlowMode @< The new mode
        )

        @ Applies the last commanded mode on the component thread
        internal port setModeInternal hook

        # ----------------------------------------------------------------------
        # Parameters
        # ----------------------------------------------------------------------

        @ schedIn ticks to wait for the old pacing output's status when a pending mode changes
        @ the pacing output, and before ReturnOverdue. 0 waits for ever
        param STATUS_TIMEOUT_TICKS: U32 default 0

        # ----------------------------------------------------------------------
        # Events
        # ----------------------------------------------------------------------

        @ SET_MODE was received
        event ModeCommanded(
            mode: ComFlowSplitterCfg.ComFlowMode @< The commanded mode
        ) severity activity low format "Mode {} commanded"

        @ A frame is out, so the commanded mode waits for it to complete
        event ModeChangePending(
            mode: ComFlowSplitterCfg.ComFlowMode @< The pending mode
        ) severity activity low format "Mode {} pending until the frame out completes"

        @ SET_MODE named the mode in effect, so the pending mode is canceled
        event ModeChangeCanceled(
            mode: ComFlowSplitterCfg.ComFlowMode @< The pending mode that was canceled
        ) severity activity low format "Pending mode {} canceled"

        @ A mode took effect
        event ModeChanged(
            oldMode: ComFlowSplitterCfg.ComFlowMode @< The mode before the change
            newMode: ComFlowSplitterCfg.ComFlowMode @< The mode after the change
            trigger: ModeChangeTrigger @< What applied the change
        ) severity activity high format "Mode changed from {} to {} at {}"

        @ The old pacing output sent no status within STATUS_TIMEOUT_TICKS
        event StatusTimeout(
            outputNum: FwIndexType @< The old pacing output
            ticks: U32 @< The timeout that expired, in schedIn ticks
        ) severity warning high format "Output {} sent no status in {} ticks: FAILURE sent upstream"

        @ The PACING output has not returned the frame out within STATUS_TIMEOUT_TICKS. A
        @ return is never timed out, so the stream stays stopped until it returns
        event ReturnOverdue(
            outputNum: FwIndexType @< The PACING output of the frame out
            ticks: U32 @< STATUS_TIMEOUT_TICKS, in schedIn ticks
        ) severity warning high format "Output {} has not returned the frame in {} ticks: the stream is stopped"

        @ No buffer was available for a best-effort copy
        event CopyAllocationFailed(
            outputNum: FwIndexType @< The best-effort output
            bytes: FwSizeType @< The size requested, in bytes
        ) severity warning low format "Output {}: no buffer of {} bytes for a copy" \
            throttle 5 every { seconds = 60 }

        @ A BEST_EFFORT output was not ready, so it got no copy of a frame
        event FrameDropped(
            outputNum: FwIndexType @< The BEST_EFFORT output
            outputState: OutputState @< The state of the output
        ) severity warning low format "Output {} is {}: no copy sent" \
            throttle 2 every { seconds = 300 }

        @ A status came from an output that it does not apply to
        event UnexpectedStatus(
            outputNum: FwIndexType @< The output
            status: Fw.Success @< The status received
            outputState: OutputState @< The state of the output when it arrived
        ) severity warning low format "Output {} sent {} while {}" \
            throttle 5 every { seconds = 60 }

        # ----------------------------------------------------------------------
        # Telemetry
        # ----------------------------------------------------------------------

        @ The current mode
        telemetry Mode: ComFlowSplitterCfg.ComFlowMode update on change

        @ The state of each output
        telemetry States: OutputStates update on change

        @ Frames and copies sent to each output
        telemetry FramesSent: OutputCounts update on change

        @ Frames not sent to each BEST_EFFORT output: not ready, no copy buffer, the output
        @ unconnected, or bufferAllocate unconnected
        telemetry FramesDropped: OutputCounts update on change

        @ flushIn calls not passed to flushOut: from an output that was not the pacing output,
        @ or with flushOut unconnected
        telemetry FlushesIgnored: OutputCounts update on change

        @ Statuses from each output that did not apply to it
        telemetry UnexpectedStatuses: OutputCounts update on change

        @ Statuses dropped: beyond MaxQueuedStatuses queued for their output, or with the queue full
        telemetry StatusesDropped: U32 update on change

        # ----------------------------------------------------------------------
        # Special ports
        # ----------------------------------------------------------------------

        @ Port for requesting the current time
        time get port timeCaller

        @ Enables command handling
        import Fw.Command

        @ Enables event handling
        import Fw.Event

        @ Enables telemetry channels handling
        import Fw.Channel

        @ Port to return the value of a parameter
        param get port prmGetOut

        @ Port to set the value of a parameter
        param set port prmSetOut
    }
}
