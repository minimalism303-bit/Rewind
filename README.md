# Rewind (VST3) — reverse riser + hit

Build: push this folder to a GitHub repo -> Actions builds it on Windows -> download "Rewind-VST3-Windows" artifact -> copy Rewind.vst3 to C:\Program Files\Common Files\VST3.

- Drag & drop audio onto the plugin (or LOAD SAMPLE)
- Drag "DRAG TO PLAYLIST" into FL to drop the full rendered riser+hit (also saved in Documents\Rewind Exports)
- MIDI note triggers riser -> hit
- Riser: Length (tempo-synced), Lush (reverb), Fade In, Vol
- White noise layer that swells with the riser
- Filter sweep (LP/HP/BP) start->end freq + resonance across the riser
- Volume duck: 1/4, 1/8, 1/16, 1/32, accelerating 1/4>1/32, 1/8>1/64, depth
- Ping-pong delay: synced time, feedback, mix
