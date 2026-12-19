"""Generate the two instrumental cues once using the project's private-key reader."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import generate_elevenlabs_audio as g

g.OUTPUT = g.ROOT / 'build/flight19-audio'
g.FORMAT = 'mp3_48000_192'
theme = ("Original instrumental score for a high altitude sci-fi courier flying above a storm at dawn. "
         "D minor, with an uplifting Dorian lift. Signature rising motif D A C E D, a waltzing echo across straight 4/4. "
         "Expressive live cello and airy felt piano against warm analog synthesizers. Cinematic, intimate, lush stereo. "
         "Clear dynamics and space in the midrange for gameplay. No voice, choir, speech, sound effects or dubstep. "
         "Enter directly on the downbeat. A continuous loop with no fade or ending cadence. ")
g.ASSETS = [
    dict(name='first_light', kind='music', title='First Light',
         body=dict(model_id='music_v2_5', music_length_ms=40000, force_instrumental=True,
                   prompt=theme + "Menu. 80 BPM. Solo felt piano states the hook over an evolving shimmering string ensemble. "
                   "A warm cello answers. Quiet heartbeat of muted synth pulses, soft tape delay. Hopeful and wistful, understated. No drums.")),
    dict(name='cloud_racer', kind='music', title='Cloud Racer',
         body=dict(model_id='music_v2_5', music_length_ms=80000, force_instrumental=True,
                   prompt=theme + "Combat. 160 BPM, energetic melodic orchestral drum and bass. Launch immediately into a liquid rolling breakbeat, "
                   "clean punchy kick, crisp syncopated snare, agile string ostinato, a deep tuneful bassline and spacious piano hook. "
                   "Add soaring French horns and bowed strings after 16 bars, a brief four-bar suspended passage, then a powerful final variation. "
                   "Finish in motion at full groove. No harsh distortion, risers or braams."))
]
if __name__ == '__main__':
    raise SystemExit(g.main())
