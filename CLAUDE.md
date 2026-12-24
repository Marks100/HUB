# HUB

Firmware for the hub of a vehicle's receiver network, on the STM32F103C8 (Cortex-M3): it powers and follows the ERX receivers on two ports, reads their identity,
gathers the tyre sensor frames they hear, and answers a diagnostic tester on the vehicle's CAN, for itself and (`DIAG_GW`) for every ERX. Three images: BM (boot manager) ->
FBL (CAN UDS flash bootloader) -> APP (application). Two boards from the same sources: `SUPER_PILL` (the default: panel, NRF24, ESP01, vehicle simulation) and `BLUE_PILL` (CAN, ERX, UDS).

## Layout
- `APP/`, `BM/`, `FBL/`: the three images (`Src/`, `Makefile`, `linker_script/`; the APP also has `sources.mk`, `project.yml` and `test/`). `Common_Src/`: code shared by them (HAL, `PROJ_CONFIG`,
  `BOOT_HANDOFF`, `DATASET_CFG`, `FBL_NVM_BLOCKS`, `VPM_CFG`), `MEMORY_MAP/memory_map.ld`, and the build files (`image.mk`, `rules.mk`).
- `xCOMMON_MODULES/`: a git submodule (Marks100/common_modules, tracking develop) holding the shared modules, the test models (`test/support/models/TMD_*`) and the virtual STM32F103
  (`test/support/VHW_STM32F10X`). `BuildEnv/` is a submodule too (Marks100/build_env, tracking develop). A change inside a submodule shows as `m <name>` in this repo: commit it in the
  submodule first, then commit the updated pointer here. Keep the two pins equal to the other projects' (MaxRx, Robak).
- `Tool_cfg/`: CANFLASH, Lauterbach (Trace32), J-Flash, SVD, Doxygen, signing keys, tyre data. `scripts/`: `trace32`, `launch_vscode.bat`, `create_flash_pack`, `smi_calc`, `loc_counter`, `list_git_changes`.
- `!BuildEnv_Launcher.bat` starts the build environment in `BuildEnv/` and opens `.vscode/HUB.code-workspace` (`scripts/launch_vscode.bat` installs the extensions of `.vscode/extensions.txt`).
- Tool paths come from the `TTLD` environment variable (`C:\SVN_source\Tools`).

## Build
- In `APP/`: `make` (= `all`) builds every variant: BM, FBL, APP, the dataset, the combined image `Build/<variant>/BM_FBL_APP_combined.hex` and the flash pack. `make variant_blue_pill` is one board, `app_variant` the APP alone.
  `RELEASE=y` is the size-optimised build. The signing secret `Tool_cfg/SigningKeys/hmac_secret.txt` is not in the repo (`openssl rand -hex 32`); CI uses the `HMAC_SECRET` secret.
- `Common_Src/image.mk` is how BM, FBL and APP are built (compile, link, pad, CRC, sign, memory report); each image's Makefile only lists its sources and options. Every flash and RAM address is set once, in
  `Common_Src/MEMORY_MAP/memory_map.ld`, which the three linker scripts INCLUDE. Not in it, because C and make cannot read a linker symbol: `NVM_BASE_ADDRESS` (`PROJ_config.h`) and the dataset table (`DATASET_config.h`, `APP/Makefile`).
- A change of flags (`RELEASE`, `HW_VARIANT`, `FBL_OPTIMISATION`) rebuilds everything (`build_flags.txt` of each build folder). BM and FBL are the same for every board: built once into their own `Build/` (no variant, no `-DHW_VARIANT`), as in Robak and Sleepy Sensor; only the APP has `Build/<variant>/`. No BM or FBL code may depend on `HW_VARIANT`.
- CI (`.github/workflows/ci.yml`) builds, runs the unit and software tests, commits the badges and the memory charts, and runs the SMI.

## Tests
- Software tests (the whole APP running on the virtual STM32F103, `APP/test/sw_tests`): in `APP`, `make test_sw_all`, or one file with `make test_ERX_HEARTBEAT.test`. The library they link is built from
  `APP/test/build_system/lib_sources.txt` and `lib_includes.txt`: a new xCOMMON module the APP uses must be added there too.
- Unit tests of the xCOMMON modules: `make test_unit_all` (`xCOMMON_MODULES/test/project.yml`). It builds NO TMD models.
- **Reports are the same in every project** (xCOMMON_MODULES/test): a unit test run writes the coverage report (`test/CodeCoverage/coverage.html` and a Cobertura XML, gcovr 8.6) and the PASS/FAIL page (`tests_report_banner.html` beside Ceedling's report, BuildEnv `test_report`). The Ceedling settings every unit test project shares (compiler, flags, plugins, reports, coverage) are written out at the end of each unit test project file and must stay equal; the make targets are `xCOMMON_MODULES/test/app_test_rules.mk`. CI runs gcovr 8.6 on ubuntu-24.04, and the tests badge adds up the JUnit files (BuildEnv `test_count`). Keep the xCOMMON_MODULES and BuildEnv pins equal in MaxRx, Hub, Spot Welder and Sleepy Sensor.

## Watchdog
- Two layers: `WDGM` (xCOMMON, alive supervision) and the watchdog drivers (`WDG_HW_STM32`, `WDG_HW_UJA1167A` ...). There is no `WDG` layer: `APP/Src/WDGM_CFG/WDGM_config.c` is everything the project knows about them: the SEs and their windows, the list of watchdog **devices**
  (each: its driver table, hardware configuration with its timer, a context and its credit), and `wdgm_hub_timer_start()`, which starts TIM2 (`HAL_TIM2_start_periodic_ms`, the GPT) for the IWDG driver. Each row's checkpoint is in its wrapper in `SCHED_config.c`, and `WDGM_tick()` is the last row.
- `WDGM_tick()` grants every device credit while the supervised rows run as often as expected; each driver's own timer kicks its hardware while it has credit and spends it. Nothing else may kick a watchdog, and no timer interrupt of its own. A new task that must not stop: a new SE
  (id in `WDGM_config.h`, window, wrapper). TIM2 is the IWDG's: not for a delay. A second watchdog (an SBC's) is another device, and its timer must be a cyclic row of the schedule, not an interrupt, when it shares a bus (the SPI).
- `WDGM_init()` is in `main.c` just before the scheduler. A configuration that cannot be supervised, or any watchdog that does not start as configured, is refused and the part resets. The windows are not yet tuned on hardware: they are wide on purpose.
- `test_WATCHDOG` (software test) runs the ECU past the timeout, and stops SysTick, then TIM2: the watchdog must not reset the first and must reset the other two.
## Rules from the owner
- **Names:** no `app_` / `APP_` prefix on new things. Name by bus, module (`erx_`, `diag_gw_`) or job. Code shared by FBL and APP goes in `Common_Src`.
- **No early returns:** one exit at the end of every function, guard with if-blocks.
- **sw_tests are end-to-end** (the rule of MaxRx): drive and observe through the tester, the buses and the TMD models, not by calling firmware functions or reading firmware globals. Some of this project's older tests still do
  (`test_ERX_HEARTBEAT`, `test_UDS_CLIENT`, `test_UDS_TESTER`): do not copy that into new ones.
- **Helpers** shared between tests are named `helper_*`, never `test_*` (Ceedling treats `test_*` as a test).
- **Models (TMD_*)** are the far end of a wire: no getters that expose their insides, never tested directly, never in the xCOMMON unit-test project. Faults are injected through ONE `set_fault` API.
- Use the `C_defs.h` types where they fit (`false_true_et`, `off_on_et`, `low_high_et`, `disable_enable_et`, `pass_fail_et`).
- Do requests literally and quickly. "A fixed array of 5" or "put it in the header" means exactly that.

## Style
C style rules: `.github/instructions/coding_style.instructions.md`.

## Skills
- Use the `grilling` skill (`.claude/skills/grilling/SKILL.md`, invoke it with the Skill tool) when the user says "grill me", "grill", "stress-test this" or similar, and before implementing a new module, a cross-module
  refactor or an architecture change when key decisions are still open. Do not use it for small, clear-cut edits. While grilling, do not edit any files until the user confirms a shared understanding has been reached.
- If the skill is not listed in the current session, read `.claude/skills/grilling/SKILL.md` and follow it directly.