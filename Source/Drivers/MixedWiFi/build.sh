#!/bin/bash
# build.sh OUT: MixedWiFi x86_64 (10.6 - 10.8), same tools as the SMC drivers
bash /opt/build/smc-unify-1/13-1.6.16/kit/x64.sh "$(dirname "$0")/src/MixedWiFi.cpp" "$1" ""
