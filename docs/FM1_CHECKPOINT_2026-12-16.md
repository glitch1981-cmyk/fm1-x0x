# FM-1 контрольная точка — 2026-12-16

## Назначение
Зафиксировать проверенную программную сборку для установки и пользовательской проверки на физическом M-VAVE FM-1. Это контрольная точка, а не подтверждение успешной прошивки или полного аппаратного тестирования.

## Исходное состояние
- Репозиторий: `glitch1981-cmyk/fm1-x0x`
- Рабочая ветка: `work`
- Базовый кодовый commit: `10864704a0f0d2290e16e28771df48ba7667768c`
- Конфигурация инструментов: FM6 + TR-909 + один 303.
- 808, Break и второй 303 остаются удалёнными.

## Артефакт
- Формат установки: `.fwsc` (полный пакет FM-1, приложение + загрузчик обновления).
- Имя локальной копии: `FM1-X0X-10864704.fwsc`
- SHA-256: `30cc0e2998db036f3cad5a57ecdd7949a9be901f060bb38ee01325a1c2b457ef`
- GitHub Actions artifact ID: `17041050538`
- Workflow run: `49883628128`

## Результаты автоматической проверки
- Firmware build: успешно.
- Тестовый шаг: `all tests passed`.
- Verify job: успешно; контрольные суммы артефактов совпали.
- Размер приложения: 356304 B.
- RAM (.data + .bss): 96952 / 98304 B; запас 1352 B.
- Pool: 335856 / 344064 B; запас 8208 B.
- Размер пакета `.fwsc`: 609682 B.
- Цель пакета: `FM-1_900`.

## Что ещё не подтверждено
Физическая установка на FM-1 и проверка реального звука/работы органов управления пользователем ещё не выполнены. Автоматические тесты и успешная упаковка не заменяют аппаратную проверку.

## Следующий этап после проверки на устройстве
Зафиксировать результат установки и проверить:
1. Запуск и стабильность устройства.
2. Звук FM6, 909 и 303; отсутствие пропавших/искажённых голосов.
3. Одновременную нагрузку и полифонию/плотные паттерны.
4. MIDI, сохранение паттернов и восстановление после перезапуска.
5. Поведение энкодеров, кнопок и дисплея.

Если обнаружится проблема, исправления вести от базового кодового commit `10864704a0f0d2290e16e28771df48ba7667768c`, сохраняя эту контрольную точку для сравнения.


## Результат пользовательской проверки на FM-1
Дата: 2026-12-16

Пользователь проверил сборку на физическом устройстве и сообщил:
- FM6 звучит неудовлетворительно («звучит ужасно»).
- Управление инструментом неудобное.
- Секвенсор неудобен / не соответствует ожидаемому рабочему процессу.

Статус: сборка и автоматические тесты успешны, но пользовательская аппаратная приёмка НЕ пройдена.

Эти замечания являются блокирующими. Не считать FM6, интерфейс управления или секвенсор готовыми. До следующей контрольной сборки требуется:
1. Провести технический аудит реализации FM6 и сверку с оригинальным источником/алгоритмом; найти причину неудовлетворительного звука, а не маскировать её уровнем громкости или случайными настройками.
2. Пересмотреть карту параметров и управление FM6 для живой игры.
3. Разобрать текущую модель секвенсора и переработать неудобные сценарии работы.
4. После исправлений прогнать автоматические тесты и собрать новый пакет; затем повторить физическую проверку.

Не менять состав инструментов без отдельного согласования: FM6 + TR-909 + один 303; 808, Break и второй 303 остаются удалёнными.

## 2026-12-17 — FM6 LFO isolation and RAM headroom

### LFO audit
- The FM6 adapter already owns its LFO clock in `fm6_t.clock`; it is not a global LFO shared with the 303 or TR-909.
- It is one part-level LFO shared by the six FM6 voices, matching the source architecture. The patch carries its own rate, delay, waveform and key-sync settings; the voice layer applies the original pitch- and amplitude-modulation depth/sensitivity fields.
- The source implementation retains six waveform modes. Do not replace it with a second simplified oscillator or remove the original patch modulation paths.
- Added `test_independent_lfo_instances` to `tests/host/fm6_engine_test.c`: two FM6 instances use different rates/waves; rendering one does not advance the other's phase; key-sync on one does not reset the other.
- FM6 DSP host tests and emulator UI workflow passed on commit `e75ab2ce47ad59b6c9f875ac489d8c5990e1b1fe`.

### RAM placement
- The preceding firmware build measured `.data + .bss = 98300 / 98304 B`, leaving only 4 B, while POOL used `335156 / 344064 B`.
- Commit `e75ab2ce47ad59b6c9f875ac489d8c5990e1b1fe` moves the 512-byte diagnostic scope ring `eng_scope` from ordinary BSS into the dedicated `.pool` region. No DSP engine or sound algorithm was changed.
- Target firmware build and the complete firmware test suite passed on commit `e75ab2ce47ad59b6c9f875ac489d8c5990e1b1fe`.
- Final memory: `.data + .bss = 97788 / 98304 B` (516 B free); POOL = `335668 / 344064 B` (8396 B free, 204 B above the 8192 B minimum headroom check).
- Application image: 359124 B. `.fwsc` package: 609682 B, target `FM-1_900`.
- Package SHA-256: `708b5d701caef13697ea312a817afe315df400ff8a1effd7790bd15379d5a3c3`.
- GitHub Actions run: `50056129959`; verified package artifact ID: `17117653594`.

### Three-engine regression
- Existing scenario `tests/scenarios/showcase.x0x` exercises TR-909, 303 and FM6 together through the shared sends/master.
- The full test suite on parent commit `a3ab1e8ff75e997ef1e6f628ce4ab26779282f85` completed with `all tests passed`; it includes the combined showcase scenario and bit-for-bit 303/TR-909 DSP golden-render checks.
- The `e75ab2c` commit changes only diagnostic-buffer placement. Its isolated FM6 DSP tests, emulator UI workflow, full firmware build, full regression suite and artifact verification all passed.

### Device status
No new physical FM-1 installation or listening test has been performed. The prior user acceptance issue with FM6 sound and workflow remains open; automated success is not hardware acceptance.

## 2026-12-17 — reusable LFO primitive

- Added `firmware/src/dsp/lfo.h`: generic per-instrument LFO state/configuration, 0.05..12.75 Hz rate range, bipolar Q15 output, Sine/Triangle/Square, Pitch/Timbre destination metadata.
- The module is independent of FM6/303/909 and the FX bus. Disabled and Depth=0 produce exact zero; phase advances per sample and is preserved across configuration updates.
- Added `tests/host/lfo_test.c` for rate/phase, waveform range, zero-depth/disabled behavior, clamping, independent instances and render-chunk invariance. Added the test to `tests/run_tests.sh`.
- Commits: `599d618` (utility), `ceb9776` (unit tests), `be48dc9` (test runner), `326439c` (architecture journal).
- Validation: isolated FM6 host job succeeded; emulator UI job was still running; firmware build/attestation workflow was queued when this entry was written. The full regression result is not yet known.
- Integration status: the generic utility is not yet connected to FM6. Do not treat this as completed FM6 LFO behavior or a firmware candidate. Next: complete CI, then connect the module to FM6 with Pitch/Timbre adapters and prove Depth=0 is sample-identical to the no-modulation baseline.
- 303 and TR-909 remain untouched.

## 2026-12-17 — FM6 optional modulation LFO connected

- Connected the reusable `x0x_lfo_t` utility to FM6 as an optional additive modulation layer; original Felucca patch LFO is retained unchanged.
- Added per-instance controls via `fm6_mod_lfo_set(rate, depth, waveform, destination, enabled)`.
- Phase advances per sample; the held modulation value updates at the existing 32-sample part boundary. Pitch maps to ±1 octave maximum; Timbre maps to ±1 octave of modulator level only.
- Added engine tests: Depth=0 sample identity, Pitch/Timbre audible signal changes on a modulator-rich algorithm, finite output, and exact contiguous-vs-chunked render equivalence.
- Updated direct low-level voice/frame tests to pass zero modulation offsets, preserving their isolated baseline.
- Host DSP workflow passed for `fd55dfd3ff623797e12c4fec4c4b4d9c5f591a36`. Emulator UI and firmware build/regression were still in progress at journal update time.
- Not yet wired to user-facing UI, not yet measured on the FM-1 target, and not device-listened. Do not publish as a flash candidate until full firmware CI and target RAM/pool checks pass.
## 2026-12-17 — FM6 LFO integration verification

- Full target build and full repository regression passed; host DSP tests and FM-1 browser emulator passed.
- Source tested: `fd55dfd3ff623797e12c4fec4c4b4d9c5f591a36`. Documentation-only follow-up commits record this result.
- Memory: `.data + .bss` 97,788 / 98,304 B (516 B free); DSP pool 335,688 / 344,064 B (8,376 B free). The new FM6 state adds 20 B to the pool versus the preceding build; all limits remain satisfied.
- App image 359,428 B. Package 609,682 B, identity `FM-1_900`, SHA-256 `171a5499c8a5ab5f34d1b3d59275ed309083ef48db36256a43507336d0e52e86`.
- Package artifact ID `17121378978`, workflow `50065416147`.
- Important limitation: the new LFO DSP controls are not yet persisted or mapped to the FM-1 UI. Default Depth=0 is a strict no-op, so this build preserves the current sound by default. No physical FM-1 installation/listening has been performed.
- Next: add four persisted LFO controls (Rate, Depth, Wave, Destination) and queue-safe engine/UI integration; then investigate FM6 sound distortion separately against Felucca reference renders.


## 2026-12-17 — FM6 modulation LFO: persistence, queue and UI wiring

- Extended the project sound object with four appended fields: Rate (default 64), Depth (default 0), Wave (Sine), Destination (Pitch). Existing Felucca patch LFO fields and behavior remain separate and unchanged.
- Added project-load migration for all previous sound payload layouts. Pre-SLOT/OWN projects still migrate their resolved patch into OWN; SLOT/OWN projects preserve their selected slot and OWN patch. Every old layout receives Depth=0 so the new modulation remains disabled after migration. Invalid new values are clamped on load.
- Added `C_FLFO` to the single-producer/single-consumer audio command queue. Main-loop UI changes no longer call the FM6 DSP setter directly; the audio ISR applies the complete LFO configuration.
- Added a dedicated `MOD LFO` FM6 sound page with Rate, Depth, Wave (Sine/Triangle/Square), and Destination (Pitch/Timbre). The original Felucca `LFO` page remains intact.
- Code commits: `99afa1e` (sound fields/API), `cf2d987` (queue command), `9579935` and `fd2d9e3` (storage migration and legacy OWN preservation), `9b862db` and `693d60b` (UI page and getter/setter wiring).
- Review caught and corrected the legacy migration condition: both pre-EDIT and EDIT-only payloads must preserve the resolved patch as OWN; the current condition uses the boundary before the previous full SLOT/OWN layout.
- Validation status at this journal entry: source changes are committed on `work`, but no target build, full host regression, emulator workflow or physical-device test has yet been confirmed for these new commits. Do not treat this as a new flashable firmware candidate.
- Next checks: run the full firmware build and `tests/run_tests.sh`; add/verify round-trip coverage for all four LFO values and old project migration; confirm F1–F8 and OWN recall; inspect target RAM/POOL after the sound object grows; then package only if all checks pass.


## 2026-12-17 — static integration review and regression guard

- Re-reviewed the FM6 UI route: `pref_desc()` exposes all four `R_FM6_LFO` controls; `pref_get()` reads the persisted sound fields; `pref_set()` updates the mirror and publishes the full configuration to the engine queue. The `MOD LFO` page is added within the FM6 sound group. `MAXPAGES=14` is sufficient for the current FM6 sound page count.
- Confirmed `engine_sound_defaults()` explicitly initializes Rate=64, Depth=0, Sine, Pitch, so a first boot with no stored sound has deterministic defaults.
- Added static regression guards to `tests/host/fm6_engine_wiring_test.py` for the queue consumer, engine API, four persisted fields, UI descriptor/get/set/page and legacy LFO defaults/migration.
- Updated `docs/architecture/shared-lfo.md` to supersede its earlier pre-integration status and describe the current UI/storage state.
- Validation remains pending: the available GitHub connection can read and commit source but has not returned an Actions run for the latest `work` commits. No local checkout/build environment is mounted in this session, so the test script and target compiler have not actually been run here. Do not claim the latest changes pass compilation or regression yet.
- Next: run `tests/run_tests.sh` and the target `./build.sh` from a full checkout with the Felucca SDK/reference sources; inspect any compile/test failures, then measure `.data + .bss` and DSP POOL. Add emulator persistence coverage for Rate/Depth/Wave/Destination and F1–F8/OWN recall before producing a new `.fwsc`.

## 2026-12-17 — результат host/emulator CI для FM6 MOD LFO

- Проверен commit `693d60b226d7feac4627ec1f90ae47d469695561`, содержащий исправленную маршрутизацию getter/setter для четырёх параметров MOD LFO.
- GitHub Actions workflow `FM6 DSP host tests`, run `50077678690`: оба job завершились успешно — `host` и `emulator-ui`. Host job включает компиляцию и запуск `fm6_engine_wiring_test.py`; emulator job собирает host reference и FM-1 browser emulator и выполняет `emu_test.mjs`.
- Workflow `Build and attest firmware`, run `50077679421`, был отменён до появления jobs. Это не ошибка компиляции, но и не результат сборки. На более позднем документирующем commit `12757c4657a6718070230ae311bead188bce186e` новых запусков нет, поскольку commit менял только документацию вне path-фильтра workflows.
- Следовательно, интеграция имеет успешную host/UI-эмуляторную проверку, но target build, RAM/POOL измерения, упаковка нового `.fwsc` и аппаратная проверка ещё не подтверждены. Старый `.fwsc` не считать артефактом этой интеграции.
- Следующий обязательный этап: повторно запустить workflow сборки и attest на актуальном HEAD `work`, затем проверить размеры RAM/POOL и проектную миграцию на реальном target build.


## 2026-12-17 — full target build passed and package verified

- Commit: `7a5bf07ecc3d0b0e80d7271470f70224fc5a8dcc`.
- Actions run `50079642837` (`FM6 DSP host tests`): both `host` and `emulator-ui` passed.
- Actions run `50079643646` (`Build and attest firmware`): prepare, firmware/build and verify jobs passed; repository tests ended with `all tests passed`.
- Target identity: `FM-1_900`. App image 360,472 B; package `x0x.fwsc` 609,682 B.
- Memory: `.data + .bss = 97,792 / 98,304 B` (512 B free); DSP POOL = 335,692 / 344,064 B (8,372 B free). RAM margin is tight; avoid further static allocations.
- Downloaded the workflow artifact and independently verified both package hashes against `SHA256SUMS`: `x0x.fwsc` SHA-256 `2fc5ecea890dcf7885ccadcd97cc9db521df3c5f9d1c2ae2494f30b9ececc813`; `x0x-app.bin` SHA-256 `63382e04a4b1ca6ca769eae62fa1e4fbabb64a34d3fd20754c2b1b4d32605568`.
- The package is a successful target build for the current branch. It has not yet been installed or auditioned on a physical FM-1; that remains the final hardware validation step.
