#!/bin/sh
apk add --no-cache make git >/dev/null 2>&1 || (apt-get update && apt-get install -y make git)
export PS2DEV=/usr/local/ps2dev
export PS2SDK=$PS2DEV/ps2sdk
export GSKIT=$PS2DEV/gsKit
export PATH=$PATH:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2SDK/bin
bin2c "$(find $PS2DEV -name audsrv.irx | head -1)" src/audsrv_irx.c audsrv_irx
bin2c "$(find $PS2DEV -name freesd.irx | head -1)" src/freesd_irx.c freesd_irx
for n in 0 1 2 3 4 5 6; do
  rm -f src/main.o flaffy.elf
  make SND=$n || exit 1
  cp flaffy.elf out$n.elf
done
