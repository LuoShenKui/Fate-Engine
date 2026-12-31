#!/bin/bash
set -euo pipefail
S=$(cd "$(dirname "$0")" && pwd)
D="$1"
mkdir "$D"
X=77
[[ ! -e /tmp/.X77-lock && ! -S /tmp/.X11-unix/X77 ]] || { echo "Display already exists, refusing"; exit 1; }
export DISPLAY=:$X XAUTHORITY="$D/xauth" LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe LP_NUM_THREADS=1 OMP_NUM_THREADS=1
touch "$XAUTHORITY"
xauth -f "$XAUTHORITY" add "$DISPLAY" . "$(python -c 'import secrets;print(secrets.token_hex(16))')"
xp= bp=
cleanup() {
  if [[ -n "$bp" ]]; then kill "$bp" 2>/dev/null || true; wait "$bp" 2>/dev/null || true; fi
  if [[ -n "$xp" ]]; then kill "$xp" 2>/dev/null || true; wait "$xp" 2>/dev/null || true; fi
}
trap cleanup EXIT
safe() {
  local avail tmp ws
  avail=$(awk '/MemAvailable:/{print int($2/1024)}' /proc/meminfo)
  tmp=$(df -B1 --output=avail /tmp | tail -1)
  ws=$(df -B1 --output=avail "${FATE_WORKSPACE_DIR:-$S}" | tail -1)
  printf 'RAM available=%s MiB tmp=%s workspace=%s\n' "$avail" "$tmp" "$ws"
  [[ "$avail" -ge 2800 && "$tmp" -ge 134217728 && "$ws" -ge 2147483648 ]]
}
safe
Xorg "$DISPLAY" -nolisten tcp -noreset -logfile "$D/Xorg.log" -auth "$XAUTHORITY" > "$D/xorg-console.log" 2>&1 & xp=$!
for i in $(seq 1 20); do kill -0 "$xp" || { cat "$D/xorg-console.log"; exit 1; }; if xset q >/dev/null 2>&1; then break; fi; sleep .25; done
xset q >/dev/null
blender -t 1 --factory-startup --disable-autoexec -p 0 0 1200 900 --python "$S/blender_gui_fixture.py" -- "$D" > "$D/blender-gui.log" 2>&1 & bp=$!
wait_file() {
  local n="$1" secs="$2"
  for i in $(seq 1 "$secs"); do
    if [[ -f "$D/failure.json" ]]; then cat "$D/failure.json"; exit 1; fi
    if [[ -f "$D/$n.json" ]]; then return 0; fi
    kill -0 "$bp" || { cat "$D/blender-gui.log"; exit 1; }
    safe >/dev/null || { echo "Resource floor reached"; exit 1; }
    sleep 1
  done
  echo "Timeout waiting for $n"; exit 1
}
capture() { timeout 5s import -window root -resize 960x720 -quality 72 "$D/$1.jpg"; }
request() { printf '{"stage":"%s"}\n' "$1" > "$D/request.tmp"; mv "$D/request.tmp" "$D/request.json"; }
wait_file ready 30
capture before
for phase in stroke undo redo; do
  safe
  python "$S/x11_native_pointer.py" "$D" "$phase" >> "$D/actual-input.log"
  sleep 2
  stage="$phase"; [[ "$phase" == stroke ]] && stage=after
  request "$stage"; wait_file "$stage" 8; capture "$stage"
  cat "$D/$stage.json"
done
python - "$D" <<'PY'
import json,sys,pathlib
d=pathlib.Path(sys.argv[1]);b,a,u,r=[json.loads((d/(x+".json")).read_text()) for x in ("before","after","undo","redo")]
assert a["changed_vertices"]>0 and a["max_displacement"]>1e-6,"Native stroke did not measurably change mesh"
assert u["point_sha256"]==b["point_sha256"],"Native undo not exact"
assert r["point_sha256"]==a["point_sha256"],"Native redo not exact"
assert len({q["topology_sha256"] for q in (b,a,u,r)})==1,"Topology changed unexpectedly"
assert all(q["mode"]=="SCULPT" for q in (b,a,u,r)),"Not actual sculpt mode"
PY
request save; wait_file save-complete 8
python - "$D" <<'PY'
import json,sys,pathlib
d=pathlib.Path(sys.argv[1]);s=json.loads((d/"save-complete.json").read_text());r=json.loads((d/"redo.json").read_text())
assert s["point_sha256"]==r["point_sha256"]
PY
request quit
for i in $(seq 1 5);do kill -0 "$bp" 2>/dev/null || break;sleep 1;done
kill "$bp" 2>/dev/null || true; wait "$bp" 2>/dev/null || true; bp=
kill "$xp" 2>/dev/null || true; wait "$xp" 2>/dev/null || true; xp=
unset DISPLAY XAUTHORITY
safe
timeout 12s blender -b -t 1 "$D/Fate-Native-Sculpt-Stroke-Synthetic.blend" --disable-autoexec --python-exit-code 1 --python "$S/cold_fixture.py" -- "$D" > "$D/cold.log" 2>&1
cat "$D/cold.json"
