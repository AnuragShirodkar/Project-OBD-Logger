param(
  [string]$ArduinoCli = 'C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe',
  [string]$ArduinoJson = "$env:USERPROFILE\Documents\Arduino\libraries\ArduinoJson\src"
)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
  New-Item -ItemType Directory -Force build | Out-Null
  # Neutral executable names avoid Windows' legacy installer-name heuristic.
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_update_preparation.cpp -o build/qa_preparation.exe
  if ($LASTEXITCODE) { throw 'Update preparation compilation failed' }
  & ./build/qa_preparation.exe
  if ($LASTEXITCODE) { throw 'Update preparation tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror "-I$ArduinoJson" tests/test_usb_update_protocol.cpp -o build/qa_usb_protocol.exe
  if ($LASTEXITCODE) { throw 'USB protocol compilation failed' }
  & ./build/qa_usb_protocol.exe build/usb-update-replies.jsonl
  if ($LASTEXITCODE) { throw 'USB protocol tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_can_recording.cpp -o build/test_can_recording.exe
  if ($LASTEXITCODE) { throw 'CAN recording compilation failed' }
  & ./build/test_can_recording.exe build/can-mode-fixture.asc
  if ($LASTEXITCODE) { throw 'CAN recording tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_log_timebase.cpp -o build/test_log_timebase.exe
  if ($LASTEXITCODE) { throw 'Log timebase compilation failed' }
  & ./build/test_log_timebase.exe
  if ($LASTEXITCODE) { throw 'Log timebase tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_obd_asc.cpp -o build/test_obd_asc.exe
  if ($LASTEXITCODE) { throw 'OBD ASC compilation failed' }
  & ./build/test_obd_asc.exe build/obd-mode-fixture.asc
  if ($LASTEXITCODE) { throw 'OBD ASC tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_obd_text.cpp -o build/test_obd_text.exe
  if ($LASTEXITCODE) { throw 'OBD text compilation failed' }
  & ./build/test_obd_text.exe build/obd-text-fixture.LOG
  if ($LASTEXITCODE) { throw 'OBD text tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_storage_paths.cpp -o build/test_storage_paths.exe
  if ($LASTEXITCODE) { throw 'Storage-path compilation failed' }
  & ./build/test_storage_paths.exe
  if ($LASTEXITCODE) { throw 'Storage-path tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_j1979_validation.cpp -o build/test_j1979_validation.exe
  if ($LASTEXITCODE) { throw 'J1979 data validation compilation failed' }
  & ./build/test_j1979_validation.exe
  if ($LASTEXITCODE) { throw 'J1979 data validation tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_readiness.cpp -o build/test_readiness.exe
  if ($LASTEXITCODE) { throw 'Readiness compilation failed' }
  & ./build/test_readiness.exe
  if ($LASTEXITCODE) { throw 'Readiness tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_core.cpp -o build/test_core.exe
  if ($LASTEXITCODE) { throw 'Core test compilation failed' }
  & ./build/test_core.exe
  if ($LASTEXITCODE) { throw 'Core tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror "-I$ArduinoJson" tests/test_config.cpp -o build/test_config.exe
  if ($LASTEXITCODE) { throw 'Config test compilation failed' }
  & ./build/test_config.exe
  if ($LASTEXITCODE) { throw 'Config tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror "-I$ArduinoJson" tests/test_address_selection.cpp -o build/test_address_selection.exe
  if ($LASTEXITCODE) { throw 'Address selection compilation failed' }
  & ./build/test_address_selection.exe
  if ($LASTEXITCODE) { throw 'Address selection tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror "-I$ArduinoJson" tests/test_auto_requests.cpp -o build/test_auto_requests.exe
  if ($LASTEXITCODE) { throw 'Automatic requests compilation failed' }
  & ./build/test_auto_requests.exe
  if ($LASTEXITCODE) { throw 'Automatic requests tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_sequential_polling.cpp -o build/test_sequential_polling.exe
  if ($LASTEXITCODE) { throw 'Sequential polling compilation failed' }
  & ./build/test_sequential_polling.exe
  if ($LASTEXITCODE) { throw 'Sequential polling tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_round_delay.cpp -o build/test_round_delay.exe
  if ($LASTEXITCODE) { throw 'Round delay compilation failed' }
  & ./build/test_round_delay.exe
  if ($LASTEXITCODE) { throw 'Round delay tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror "-I$ArduinoJson" tests/report_layout_coverage.cpp -o build/report_layout_coverage.exe
  if ($LASTEXITCODE) { throw 'Layout coverage reporter compilation failed' }
  & ./build/report_layout_coverage.exe config.json
  if ($LASTEXITCODE) { throw 'Layout coverage report failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_capture.cpp -o build/test_capture.exe
  if ($LASTEXITCODE) { throw 'Capture test compilation failed' }
  & ./build/test_capture.exe
  if ($LASTEXITCODE) { throw 'Capture tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_run_control.cpp -o build/test_run_control.exe
  if ($LASTEXITCODE) { throw 'Run-control test compilation failed' }
  & ./build/test_run_control.exe
  if ($LASTEXITCODE) { throw 'Run-control tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_exit_confirmation.cpp -o build/test_exit_confirmation.exe
  if ($LASTEXITCODE) { throw 'Exit confirmation compilation failed' }
  & ./build/test_exit_confirmation.exe
  if ($LASTEXITCODE) { throw 'Exit confirmation tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_obd_link_status.cpp -o build/test_obd_link_status.exe
  if ($LASTEXITCODE) { throw 'OBD link-status compilation failed' }
  & ./build/test_obd_link_status.exe
  if ($LASTEXITCODE) { throw 'OBD link-status tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_communication_recovery.cpp -o build/test_communication_recovery.exe
  if ($LASTEXITCODE) { throw 'Communication recovery compilation failed' }
  & ./build/test_communication_recovery.exe
  if ($LASTEXITCODE) { throw 'Communication recovery tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_discovery.cpp -o build/test_discovery.exe
  if ($LASTEXITCODE) { throw 'Discovery test compilation failed' }
  & ./build/test_discovery.exe
  if ($LASTEXITCODE) { throw 'Discovery tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_trace.cpp -o build/test_trace.exe
  if ($LASTEXITCODE) { throw 'Trace test compilation failed' }
  & ./build/test_trace.exe
  if ($LASTEXITCODE) { throw 'Trace tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_mode4_feedback.cpp -o build/test_mode4_feedback.exe
  if ($LASTEXITCODE) { throw 'Mode 04 feedback compilation failed' }
  & ./build/test_mode4_feedback.exe
  if ($LASTEXITCODE) { throw 'Mode 04 feedback tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_log_rotation.cpp -o build/test_log_rotation.exe
  if ($LASTEXITCODE) { throw 'Log rotation test compilation failed' }
  & ./build/test_log_rotation.exe
  if ($LASTEXITCODE) { throw 'Log rotation tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_filter.cpp -o build/test_filter.exe
  if ($LASTEXITCODE) { throw 'Filtering test compilation failed' }
  & ./build/test_filter.exe
  if ($LASTEXITCODE) { throw 'Filtering tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_mtp_visibility.cpp -o build/test_mtp_visibility.exe
  if ($LASTEXITCODE) { throw 'MTP visibility compilation failed' }
  & ./build/test_mtp_visibility.exe
  if ($LASTEXITCODE) { throw 'MTP visibility tests failed' }
  & g++ -std=c++11 -Wall -Wextra -Werror tests/test_sd_exit.cpp -o build/test_sd_exit.exe
  if ($LASTEXITCODE) { throw 'SD exit compilation failed' }
  & ./build/test_sd_exit.exe
  if ($LASTEXITCODE) { throw 'SD exit tests failed' }
  & $ArduinoCli compile --fqbn teensy:avr:teensy41:usb=serialmtp --build-path build/teensy41 TeensyOBDSDLogger
  if ($LASTEXITCODE) { throw 'Teensy compilation failed' }
} finally { Pop-Location }
