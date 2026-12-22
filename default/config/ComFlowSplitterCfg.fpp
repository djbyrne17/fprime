# ======================================================================
# FPP file for Svc.ComFlowSplitter configuration
# ======================================================================

module Svc {

  module ComFlowSplitterCfg {

    @ Number of outputs (com adapters) of each ComFlowSplitter instance
    constant NumOutputs = 4

    @ Number of constants in ComFlowMode. Keep equal to the count of its constants:
    @ the component checks this at compile time
    constant NumModes = 4

    @ The modes of the splitter. Projects rename and add modes in their
    @ override of this file; each mode is one row of the mode table passed
    @ to configure(). The values must be 0 to NumModes - 1 (give none
    @ explicitly): a mode indexes the table, and configure() asserts this
    enum ComFlowMode: U8 {
      MODE_0 @< Mode 0
      MODE_1 @< Mode 1
      MODE_2 @< Mode 2
      MODE_3 @< Mode 3
    }

  }

}
