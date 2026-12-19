#!/usr/bin/env python3
"""ElevenLabs Unreal soundtrack and signature effects; uses resumable receipts."""
import sys
import generate_elevenlabs_audio as generator

generator.OUTPUT = generator.ROOT / "qa/ui17/audio"
generator.FORMAT = "mp3_48000_192"
STYLE = (
    "Original instrumental sci-fi mech heist soundtrack, 150 BPM with a 75 BPM half-time groove. "
    "A memorable original three-note descending metallic synth motif, deep controlled mono sub, "
    "weighty punchy kick and dry enormous snare, textured industrial percussion. Premium cinematic "
    "electronic production, rich midrange, restrained high end, clean transients. No voices, chants, "
    "speech or literal gunfire. Leave transient space for game sound effects. "
)
generator.ASSETS = [
    {"name": "stormrunner_combat", "kind": "music", "title": "Stormrunner — combat",
     "body": {"model_id": "music_v2_5", "music_length_ms": 76800, "force_instrumental": True,
              "prompt": STYLE + "48 bars of driving heavy dubstep. Start immediately on a full groove; syncopated growling bass answers the motif. Evolve each eight-bar phrase with fills, a brief two-bar tension lift halfway, then a heavier final drop. Powerful but never a constant wall of sound. End on a bar boundary at full energy with no fade, suitable for a game loop."}},
    {"name": "stormrunner_hangar", "kind": "music", "title": "Stormrunner — hangar",
     "body": {"model_id": "music_v2_5", "music_length_ms": 38400, "force_instrumental": True,
              "prompt": STYLE + "Restrained heroic hangar theme. Spacious evolving warm analog pads, distant rain-like granular texture, sparse half-time percussion, the descending three-note motif in a clear glass-metal pluck. Confident anticipation, mysterious sky fortress. Gentle sub pulses, no aggressive drop. A coherent 24-bar looping composition with subtle development, no fadeout."}},
]
for name, length, description in [
    ("kinetic_fire", 1.0, "One single futuristic carbine shot at time zero: dry ballistic crack, tight chesty low-mid punch, quick mechanical bolt clack, brief spark tail. Precision machined and tactile. Short decay, silence after. No firing sequence."),
    ("armor_impact", 1.0, "One immediate projectile impact on thick mech armor: sharp ceramic crunch, compact metal knock, brittle tiny fragments. Tight dry transient and very short decay. No second impact or giant explosion."),
    ("machine_break", 2.5, "One combat robot destruction at time zero: heavy mechanical rupture, crunchy plates breaking, electrical snap, small tumbling debris, dying descending servo whine. Weighty but compact, tail dies within two seconds."),
    ("pulse", 3.0, "One signature reactor discharge at time zero: huge electromagnetic crack, deep tight concussive thump, widening crystalline ion shockwave, descending electrical aftermath. Powerful storm energy, crisp attack and controlled short tail. No charging intro."),
    ("dash", 1.0, "One short mech booster dash at time zero: compressed air slam, turbine acceleration, metallic servo flick, tight directional electric whoosh, clean stop. Athletic and heavy, under half a second then silence."),
    ("absorb", 1.0, "One satisfying energy harvest at time zero: tiny sharp magnetic snap, brief ascending glass-metal chirp and warm electrical gulp. Positive clear reward, subtle and compact under 300 milliseconds then silence. Not a weapon shot."),
    ("guardian_break", 3.5, "One enormous mechanical guardian destruction: deep armored chassis rupture, layered metal fracture, collapsing reactor bass impact and cascading electrical debris. Dramatic final descending power-down tail. Immediate attack; no buildup."),
]:
    generator.ASSETS.append({"name": name, "kind": "sfx", "title": "Stormrunner — " + name,
                             "body": {"duration_seconds": length, "text": description + " Isolated game sound. No music, voice or ambience."}})

if __name__ == "__main__":
    if "--sfx" in sys.argv:
        sys.argv.remove("--sfx")
        generator.OUTPUT /= "sfx"
        generator.FORMAT = "mp3_44100_128"
        generator.ASSETS = [a for a in generator.ASSETS if a["kind"] == "sfx"]
    else:
        generator.ASSETS = [a for a in generator.ASSETS if a["kind"] == "music"]
    raise SystemExit(generator.main())
