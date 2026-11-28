#!/bin/sh
apk add --no-cache make git >/dev/null 2>&1 || (apt-get update && apt-get install -y make git)
export PS2DEV=/usr/local/ps2dev
export PS2SDK=$PS2DEV/ps2sdk
export GSKIT=$PS2DEV/gsKit
export PATH=$PATH:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2SDK/bin
A=$(find $PS2DEV -name audsrv.irx | head -1)
F=$(find $PS2DEV -name freesd.irx | head -1)
echo "audsrv: $A  freesd: $F"
bin2c "$A" src/audsrv_irx.c audsrv_irx
bin2c "$F" src/freesd_irx.c freesd_irx
make
