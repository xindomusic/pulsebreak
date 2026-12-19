"""Original Skybound audio. Dry run unless explicitly passed --generate."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import generate_elevenlabs_audio as g

g.OUTPUT = g.ROOT/'build/sky22/audio'
g.FORMAT = 'mp3_48000_192'
g.ASSETS = []
theme = ("Compose an original, fully instrumental cinematic space opera score. Huge emotional scale, "
         "D minor moving into luminous D dorian. Signature four note call D, A, F, E with a long suspended "
         "final note. Broad live orchestral soundstage, deep controlled low end, intimate bow texture, detailed "
         "transients, dark analog synth pulses, wide evolving harmonies. State the theme in the opening two seconds. "
         "Continuous seamless game loop, no spoken words, singers, choir, EDM, chiptune, lasers or sound effects. ")
for name, seconds, prompt in [
    ('ascendant', 72, "Flight over orbital shipyards at sunrise. 120 BPM 4/4. A noble French horn section calls over a relentless galloping cello and viola ostinato, deep resonant tribal war drums and a shimmering clockwork arpeggio. Full momentum from beat one. Climb through swelling upper strings, pull back to a weightless breath halfway then resolve into an exhilarating soaring countertheme. Leave space for combat."),
    ('singularity', 48, "The colossal machine awakens in orbit. 160 BPM. Colossal half-time interlocking low brass and bowed basses in syncopated unison, thunderous taiko and toms under a fiery high string ostinato. Sharp dynamic gaps. Develop the horn motif in a heroic rising answer to ominous contrabass trombones. Start in full battle, enormous drive."),
    ('aphelion', 36, "Title screen, a lone pilot before a vast ringed planet. 80 BPM, immersive, contemplative. Soft isolated felt piano and a solo cello give the call, answered by distant horns, radiant glass harmonics, an enormous swelling pipe organ pedal and glacial strings. Intimate detail and slowly opening sense of wonder. No drums.")]:
    g.ASSETS.append(dict(name=name,kind='music',title=name.title(),body=dict(model_id='music_v2_5',music_length_ms=seconds*1000,force_instrumental=True,prompt=theme+prompt)))
for name, length, prompt in [
    ('railshot',1.0,'Single compact electromagnetic mech railgun, instant air ripping snap, thick short low chest punch and a precisely machined breech cycle. Tiny electrical sizzle. One shot, very short dry tail. No chirp or pitch sweep.'),
    ('slug',1.0,'One powerful armor piercing magnetic autocannon shot. Cracking supersonic snap, tight chunky bass burst, subtle late metal bolt action. Dry and close. One fast transient, no beeping.'),
    ('ignition',1.85,'Paired rocket boots fire once, hydraulic latch, explosive bass ignition then airy white hot jet roar with a whistling turbine rushing upwards, easing into air.'),
    ('cruise',3.4,'Inside the cockpit, sustained twin ion thruster glide at speed. Deep steady smooth jet core with wide turbulent air streaming across metal fins. Already running. No revving, engine start or stop.'),
    ('feet',1.35,'A several ton walking mech lands on the steel flight deck. Massive immediate bass slam, two close titanium heel clunks, suspension compresses and hydraulic pressure hisses out.'),
    ('phase',1.15,'A fast lateral sci fi phase dash, a brief vacuum suction followed by a powerful sharp stereo Doppler whip of air and granular electricity racing past.'),
    ('shield',1.3,'A projectile caught by a magnetic shield, metallic snap swallowed by a gorgeous resonant glass harmonic shimmer, subtle low pulse like a deep bell. A single positive energy pickup.'),
    ('detonate',2.8,'Single radial energy shockwave, violent low-frequency implosion, enormous punch through the chest, expanding sheet of ripping lightning, stereo dust and metallic shrapnel cascading outwards.'),
    ('armor',1.1,'One bullet impacting heavy ceramic and titanium plate. Short dry dense crunch, brittle pieces scatter with tiny bright ticks. No ringing.'),
    ('wreck',1.9,'A robot being ripped apart by internal pressure. Sudden punch, metal sheets snap apart, loose fragments rattle and electrical failure crackles. No bell.'),
    ('charge',1.05,'Giant electromagnetic weapon charging up for precisely one second, low ominous pulse rising to a tight crystalline electrical whine, crackling as it accelerates, then abrupt cutoff before firing.'),
    ('beam',1.85,'Single continuous massive white hot particle beam, abrupt thunderous attack into a sustained sizzling sheet of lightning with a deep smooth resonant sub harmonic, violent electrical fluctuations. No pulses or engine.'),
    ('reactor',4.0,'A huge space battleship reactor ruptures, terrifying low concussion with secondary explosions rushing past, great tearing metal hull collapsing, weighty structural rumble, a spacious long tail of falling hot debris.'),
    ('acquire',1.4,'Beautiful spatial reward sound for flying through a holographic relay. Clear bright struck crystal harmonics tuned D and A, warm magnetic swell, glittering echo trailing away.'),
    ('transit',2.8,'Monumental hyperspace jump, immense buildup of suction for half a second then punch through the sound barrier into diffuse sparkling stardust, broad stereo tail.')]:
    g.ASSETS.append(dict(name=name,kind='sfx',title=name.title(),body=dict(duration_seconds=length,text=prompt+' Cinematic sci-fi game sound. Immediate onset. No voices, music or background noise.')))
if __name__ == '__main__':
    bank = g.ASSETS
    for kind, fmt in [('music','mp3_48000_192'), ('sfx','mp3_44100_128')]:
        g.ASSETS = [a for a in bank if a['kind']==kind]
        g.FORMAT = fmt
        if g.main():
            raise SystemExit(1)
