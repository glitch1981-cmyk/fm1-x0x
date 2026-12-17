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
