# F´ (F Prime) Component Development Checklist

**Component Name:** ComFlowSplitter  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-19  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.5.0 for `Svc/ComFlowSplitter` at `b73c6375b63b`. 🟢 YES 61, 🟠 NO 1, ⚪ N/A 7, 🔵 REVIEW 0, ⚫ UNCHECKED 4._
_Section fingerprints (inputs each section judges): 1=6da9d25d12f9 2=0b6dea684e92 3=ad3042963932 4=709a76d66f47 5=e43f3311448d_
_Stage: **implementation** (implementation and unit test); sections due: 1, 2, 3, 4_

## Status Legend

| Status | Meaning |
|--------|---------|
| 🟢 YES | Item satisfied -- verified by a tool (or attested by the checked record). |
| 🟠 NO | Not satisfied -- a tool found a violation; see Notes. |
| ⚪ N/A | Not applicable -- the model declares nothing this item concerns. |
| 🔵 REVIEW | Needs a human or LLM judgement; the rule to apply is in Notes. |
| ⚫ UNCHECKED | The deciding tool did not run (missing input, tool or license ack); see Notes. |

**Note:** Any status other than **🟢 YES** requires an explanation in the **Notes** column. A Status cell reads `<status> @<commit>`: decided by the tool at that commit; `by review` when a reviewer decided a row the tool left open; `overridden by reviewer` when a reviewer replaced the tool's verdict (reason in Notes).

## Definitions

| Term | Definition |
|------|------------|
| SDD | Software Description Document — the design documentation for the component. |
| Block diagram | A diagram illustrating the component's ports (and their directions/types), used to visualize the component's interfaces. |

_clang-tidy: 45 rules run; 0 finding(s) in autocoded files were set aside (autocoder, not component)._

## 1. Requirements

| # | Item | Status | Notes |
|---|------|--------|-------|
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🟢 YES @b73c6375b63b by review |  |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🟢 YES @b73c6375b63b by review |  |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🟢 YES @b73c6375b63b by review |  |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🟢 YES @b73c6375b63b by review |  |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @b73c6375b63b by review | No hardware port or driver in ComFlowSplitter.fpp; outputs are Svc.Com adapters (SVC-COMFLOWSPLITTER-043). |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | ⚪ N/A @b73c6375b63b by review | No runtime-performance requirement: frame pace is set by the PACING adapter; SDD sec 6 Limitation states the send-time cost. |
| 1.7 | Does every requirement specify a verification method? | 🟢 YES @b73c6375b63b | R8 pass (55 requirement(s) checked) |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @b73c6375b63b | D9 pass (external references table: Other F Prime `docs/reference/communication-adapter-interface.md` at `a297efff193` (v4.4.0-171): [Communication Adapter Interface](../../../docs/reference/communication-adapter-interface.md)) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟢 YES @b73c6375b63b | SDD pass (tier platinum) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟢 YES @b73c6375b63b | D9 pass (external references table: Other F Prime `docs/reference/communication-adapter-interface.md` at `a297efff193` (v4.4.0-171): [Communication Adapter Interface](../../../docs/reference/communication-adapter-interface.md)) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | 🟢 YES @b73c6375b63b | D7 pass (13 port(s) checked) |
| 2.4 | Are the component input port behaviors described in the SDD? | 🟢 YES @b73c6375b63b | D10 pass (6 input port(s) checked) |
| 2.5 | Are the component input port handlers defined? | 🟢 YES @b73c6375b63b | D1 pass (6 input port(s) checked) |
| 2.6 | Are the component command handlers defined? | 🟢 YES @b73c6375b63b | D2 pass (1 command(s) checked) |
| 2.7 | Are the component sequence diagrams documented? | 🟢 YES @b73c6375b63b | D9 pass (external references table: Other F Prime `docs/reference/communication-adapter-interface.md` at `a297efff193` (v4.4.0-171): [Communication Adapter Interface](../../../docs/reference/communication-adapter-interface.md)) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟢 YES @b73c6375b63b | D9 pass (external references table: Other F Prime `docs/reference/communication-adapter-interface.md` at `a297efff193` (v4.4.0-171): [Communication Adapter Interface](../../../docs/reference/communication-adapter-interface.md)) |
| 2.9 | Are the state machine actions defined? | ⚪ N/A @b73c6375b63b | D3: no state machines declared |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | 🟢 YES @b73c6375b63b | D8 pass (17 dictionary item(s) checked) |
| 2.11 | Are component data products documented and consistent with the FPP model? | 🟢 YES @b73c6375b63b | D8 pass (17 dictionary item(s) checked) |
| 2.12 | Are all data product containers assigned a default priority? | ⚪ N/A @b73c6375b63b | D4: no data product containers declared |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | 🟢 YES @b73c6375b63b | R6 pass (13 port(s) traced against 55 requirement(s); 13 covered by companion/SDD evidence)<br>D10 pass (6 input port(s) checked) |
| 2.14 | Are port directions and types as expected? | 🟢 YES @b73c6375b63b | D7 pass (13 port(s) checked) |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟢 YES @b73c6375b63b | D9 pass (external references table: Other F Prime `docs/reference/communication-adapter-interface.md` at `a297efff193` (v4.4.0-171): [Communication Adapter Interface](../../../docs/reference/communication-adapter-interface.md)) |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟢 YES @b73c6375b63b | D5 pass (55 requirement(s) checked) |
| 2.17 | Does the component FPP compile and generate auto-code? | 🟢 YES @b73c6375b63b | D6 pass (1 FPP file(s) checked) |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @b73c6375b63b | I1 pass (0 dependency module(s) checked; 1 provided by FPP/implicit framework dependencies) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @b73c6375b63b | I2 pass (1 log(s) scanned) |
| 3.3 | Are all loops properly terminated/bounded? | 🟢 YES @b73c6375b63b | `cpp/fprime/jpl-c/loop-bounds` 0 findings |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @b73c6375b63b | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @b73c6375b63b | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @b73c6375b63b | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟢 YES @b73c6375b63b | `cpp/fprime/global-mutable-variable` 0 findings |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟢 YES @b73c6375b63b | `cpp/fprime/public-data-member` 0 findings |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @b73c6375b63b | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @b73c6375b63b | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟢 YES @b73c6375b63b | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚪ N/A @b73c6375b63b | I3: no data product containers declared |
| 3.13 | Are all commands acknowledged with success/failure? | 🟢 YES @b73c6375b63b | `cpp/fprime/command-response` 0 findings |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @b73c6375b63b | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @b73c6375b63b | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟢 YES @b73c6375b63b | `cpp/fprime/checking-parameter-values` 0 findings |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟢 YES @b73c6375b63b | `cpp/fprime/jpl-c/use-of-assertions-density` 0 findings |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @b73c6375b63b | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @b73c6375b63b | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @b73c6375b63b | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @2f0726aba6e6 by review | No ISR: an active component with queued port, command and internal handlers only |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @b73c6375b63b | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @2f0726aba6e6 by review | No interrupts: the component touches no hardware |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @b73c6375b63b | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @b73c6375b63b | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟢 YES @b73c6375b63b | `cpp/fprime/compound-statements` 0 findings |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟢 YES @b73c6375b63b | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` 0 findings |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟢 YES @b73c6375b63b | `cpp/fprime/unchecked-array-index` 0 findings<br>`cpp/fprime/checking-parameter-values` 0 findings |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @b73c6375b63b | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟢 YES @b73c6375b63b | `cpp/fprime/for-header-flow-control` 0 findings |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @b73c6375b63b | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟢 YES @b73c6375b63b | `cpp/fprime/jpl-c/checking-return-values` 0 findings |
| 3.33 | Verify units are incorporated into variable name, where applicable | 🟢 YES @2f0726aba6e6 by review |  |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟢 YES @b73c6375b63b | `cpp/fprime/magic-numbers` 0 findings<br>`cpp/fprime/define-constant` 0 findings |
| 3.35 | Verify no use of printf | 🟢 YES @b73c6375b63b | `cpp/fprime/no-printf` 0 findings |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟢 YES @b73c6375b63b | `cpp/fprime/jpl-c/basic-int-types` 0 findings |
| 3.37 | Does the component pass static analysis? | 🟢 YES @b73c6375b63b | I4 pass (0 finding(s) in module; threshold medium) |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟢 YES @2f0726aba6e6 by review |  |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | ⚫ UNCHECKED @b73c6375b63b | U1 not run: not done yet: no published unit-test artifacts given (--artifacts-dir) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @b73c6375b63b | U3 pass (3 dependency module(s) checked) |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟢 YES @2f0726aba6e6 by review |  |
| 4.4 | Do the unit tests pass a memory leak check? | ⚫ UNCHECKED @b73c6375b63b | U4 not run: not done yet: the leak check (the unit tests run under LeakSanitizer, with --build) has not been run |
| 4.5 | Is there sufficient code coverage? | 🟢 YES @b73c6375b63b | U5 pass (line coverage 99.70% (threshold 80.00%)) |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟢 YES @b73c6375b63b | `cpp/fprime/incomplete-code` 0 findings<br>`cpp/fprime/no-printf` 0 findings |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | ⚫ UNCHECKED @b73c6375b63b | C1 not run: not done yet: component 'ComFlowSplitter' is not instantiated in any deployment in the list of CI-built deployments that could be read; not read: LedBlinker: no checkout of fprime-community/fprime-workshop-led-blinker at /root/.cache/fprime-auto-checklist/projects/fprime-workshop-led-blinker; FprimeSoakTestReference: no checkout of fprime-community/fprime-soak-test-reference at /root/.cache/fprime-auto-checklist/projects/fprime-soak-test-reference; CuriosityReference: no checkout of fprime-community/fprime-samd-reference at /root/.cache/fprime-auto-checklist/projects/fprime-samd-reference; ZephyrReference: no checkout of fprime-community/fprime-zephyr-reference at /root/.cache/fprime-auto-checklist/projects/fprime-zephyr-reference; BreadboardGds: no checkout of fprime-community/fprime-vorago-reference at /root/.cache/fprime-auto-checklist/projects/fprime-vorago-reference; MlpackExampleDeployment: no checkout of fprime-community/fprime-mlpack-reference at /root/.cache/fprime-auto-checklist/projects/fprime-mlpack-reference; ExamplesDeployment: no checkout of nasa/fprime-examples at /root/.cache/fprime-auto-checklist/projects/fprime-examples |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟠 NO @b73c6375b63b | Human: Run the flight deployment that instantiates this component on the target hardware and record platform, deployment, commit, date, result and tester in docs/hardware-run.md (check C2 validates the record).<br>C2: no docs/hardware-run.md: record the hardware run (Platform, Deployment, Commit, Date, Result, Tester); CI deployments not read: LedBlinker: no checkout of fprime-community/fprime-workshop-led-blinker at /root/.cache/fprime-auto-checklist/projects/fprime-workshop-led-blinker; FprimeSoakTestReference: no checkout of fprime-community/fprime-soak-test-reference at /root/.cache/fprime-auto-checklist/projects/fprime-soak-test-reference; CuriosityReference: no checkout of fprime-community/fprime-samd-reference at /root/.cache/fprime-auto-checklist/projects/fprime-samd-reference; ZephyrReference: no checkout of fprime-community/fprime-zephyr-reference at /root/.cache/fprime-auto-checklist/projects/fprime-zephyr-reference; BreadboardGds: no checkout of fprime-community/fprime-vorago-reference at /root/.cache/fprime-auto-checklist/projects/fprime-vorago-reference; MlpackExampleDeployment: no checkout of fprime-community/fprime-mlpack-reference at /root/.cache/fprime-auto-checklist/projects/fprime-mlpack-reference; ExamplesDeployment: no checkout of nasa/fprime-examples at /root/.cache/fprime-auto-checklist/projects/fprime-examples |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟢 YES @b73c6375b63b | D7 pass (13 port(s) checked)<br>D8 pass (17 dictionary item(s) checked)<br>D9 pass (external references table: Other F Prime `docs/reference/communication-adapter-interface.md` at `a297efff193` (v4.4.0-171): [Communication Adapter Interface](../../../docs/reference/communication-adapter-interface.md))<br>SDD pass (tier platinum) |
| 5.5 | Validate that CI passes. | ⚫ UNCHECKED @b73c6375b63b | C3 not run: not done yet: CI status not consulted (needs the repository, the commit and GITHUB_TOKEN) |

## Hand-off

Nothing to review at the **implementation** stage.
