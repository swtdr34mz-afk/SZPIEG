# SZPIEG

A toy keyboard in the spirit of the Casio CT-S300, done as badly as possible: one awful "piano", a noise floor you
can't miss, a display nobody can read, buttons that were broken when it was bought, dead keys, sticky keys, a cable
that never quite sits, six AA cells on the back (FLIP OVER) - and a skin straight out of 1997.

Unofficial and independent - not affiliated with Casio.

Formats: Windows VST3 · Mac VST3, AU, Standalone (installer) · Linux VST3, LV2, Standalone · CLAP

Build: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`
Tests: `cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`
Picture: `-DSZPIEG_SNAPSHOT=ON`, then `SzpiegShot out.png [front|back] [empty|cells|on] [scale]`
