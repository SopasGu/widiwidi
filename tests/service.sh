#!/bin/bash
# Run a real service with a private socket, synthetic audio and desktop helpers.
set -euo pipefail
w=$(realpath "$1")
models=$(realpath "${WIDIWIDI_TEST_MODELS:?set WIDIWIDI_TEST_MODELS to the unpacked English models}")
temp=$(mktemp -d)
cleanup() {
  if [[ -n ${pid:-} ]]; then
    kill "$pid" 2>/dev/null || true
    wait "$pid" || true
  fi
  rm -rf -- "$temp"
}
trap cleanup EXIT
export HOME=$temp WIDIWIDI_RUNTIME=$temp/run WIDIWIDI_DATA=$temp/data WIDIWIDI_CONFIG=$temp/config
export WIDIWIDI_NO_SERVICE=1 WIDIWIDI_SOCKET=$temp/run/control.sock PATH=$temp/bin:$PATH
mkdir -p "$temp"/{data/models,bin,input}
for model in en-ru-uk.tzf tinylid.bin silero_vad.onnx; do
  ln -s "$models/$model" "$temp/data/models/$model"
done
ln -s /usr/bin/true "$temp/bin/omarchy-notification-send"
cat > "$temp/bin/omarchy-clipboard-paste-text" <<'SH'
#!/bin/bash
printf '%s\n' "$1" > "$HOME/delivery"
[[ ! -e "$HOME/fail-clipboard" ]]
SH
chmod +x "$temp/bin/omarchy-clipboard-paste-text"
cat > "$temp/bin/curl" <<'SH'
#!/bin/bash
while [[ $1 != -o ]]; do shift; done
sleep .2
printf 'invalid model' > "$2"
SH
cat > "$temp/bin/parecord" <<'SH'
#!/bin/bash
case "$*" in
  *broken*) exit 1 ;;
  *unplug*) head -c 64000 /dev/zero; sleep .2; exit 1 ;;
  *) cat "$HOME/audio.raw"; touch "$HOME/done"; exec sleep 15 ;;
esac
SH
chmod +x "$temp/bin/"{parecord,curl}
unset WIDIWIDI_NO_DOWNLOAD
"$w" service &
pid=$!
cd "$temp/input"
for _ in {1..100}; do
  if "$w" status | jq -e .ready >/dev/null; then break; fi
  sleep .05
done
"$w" status | jq -e .ready
"$w" general set enableSoundEffects false >/dev/null
"$w" general set showRecordingIndicator false >/dev/null
if "$w" language set fr > result; then exit 1; fi
jq -e '.error | contains("Checksum mismatch")' result
"$w" language show | jq -e '.language == "auto"'
[[ ! -e "$temp/data/models/fr-de.tzf" ]]
"$w" language set en >/dev/null
for device in broken unplug; do
  "$w" start --device "$device" >/dev/null || true
  for _ in {1..60}; do
    if "$w" status | jq -e '.phase == "idle" and (.error | contains("Microphone"))' >/dev/null; then break; fi
    sleep .05
  done
  "$w" status | jq -e '.phase == "idle" and (.error | contains("Microphone"))'
done
"$w" history list | jq -e '.items[0].failed and .items[0].hasAudio'
espeak-ng -v en-us+m5 -s 145 -w sample.wav 'This is a test of local voice dictation.'
"$w" transcribe sample.wav | jq -e '.ok and (.text | length > 0)'
ffmpeg -v error -i sample.wav -ar 16000 -ac 1 -f f32le "$temp/audio.raw"
record_sample() {
  rm -f "$temp/done" "$temp/delivery"
  "$w" start >/dev/null
  for _ in {1..100}; do [[ ! -e "$temp/done" ]] || break; sleep .05; done
  [[ -e "$temp/done" ]]
}
"$w" general set autoPasteEnabled false | jq -e '.autoPasteEnabled == false'
record_sample
"$w" stop | jq -e '.ok and (.text | length > 0)'
grep -Fx -- --copy-only "$temp/delivery"
"$w" general set autoPasteEnabled true | jq -e '.autoPasteEnabled == true'
touch "$temp/fail-clipboard"
record_sample
if "$w" stop > result; then exit 1; fi
grep -Fx -- --universal "$temp/delivery"
jq -e '(.error | contains("Clipboard")) and (.last.text | length > 0)' result
"$w" history clear --confirm | jq -e '.total == 0'
"$w" read | jq -e '.text == ""'
jq -e '.last == {}' "$temp/run/status.json"
rm "$temp/fail-clipboard"
record_sample
"$w" stop | jq -e '.last.text | length > 0'
"$w" general set historyEnabled false | jq -e '.historyEnabled == false'
"$w" read | jq -e '.text == ""'
jq -e '.last == {}' "$temp/run/status.json"
sha256sum "$temp/data/history.json" > history.sha256
record_sample
"$w" stop | jq -e '.ok and (.text | length > 0) and .last == {}'
grep -Fx -- --universal "$temp/delivery"
"$w" start --device unplug >/dev/null || true
for _ in {1..60}; do
  if "$w" status | jq -e '.phase == "idle" and (.error | contains("Microphone"))' >/dev/null; then break; fi
  sleep .05
done
"$w" status | jq -e '.last == {} and (.error | contains("Microphone"))'
sha256sum -c history.sha256
[[ -z $(find "$temp/data/audio" -name '*.wav' -print -quit) ]]
"$w" general set historyEnabled true | jq -e '.historyEnabled'
"$w" read | jq -e '.text | length > 0'
