export ASAN_OPTIONS=abort_on_error=1:log_path=asan_log
./cmake-build-debug/wsgbus
