O=/tmp/claude-0/s/869335298526/scratchpad/o5b; b=${1%.lakewram}; [ -f $b.state ] || exit 0
loc=$(python3 -c "
d=open('$1','rb').read(); w=d[d.index(b'RAM:131072:')+11:]; print(w[0x100]|w[0x101]<<8)"); n=$(basename $b)
[ -f $O/$n.raw.vram ] || CT_ORACLE_LOGICAL=1 build/ct.exe --peek $b.state $O/$n.raw --btnscript 0:0 >/dev/null 2>&1
r=$(CT_SHOTS=$O/$n.shot CT_SHOTS_AT=2000 CT_SHOTS_EXIT=1 CT_BATTLE_MASHA=1 TB_AUTOADV=1 CT_AUDIO_LOCKSTEP=1 CT_AUDIO_SEEDSTATE=$b.state CT_SEED_VRAM=$O/$n.raw.vram timeout 60 $O/L.exe --assets ct_assets.dat --scene $loc --loadwram $1 --walkscript l:60,n:40 2>$O/$n.err | grep -a ^o5list); [ -n "$r" ] && echo "$n $r"
