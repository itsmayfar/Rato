"""RATO new preset bank. Presets are written in real units (seconds, Hz) and converted
to RATO's normalised parameter values. Output: bank/<category>.json"""
import json, math, sys, os

def env(s):   return round(((max(s, 0.001) - 0.001) / 6.0) ** (1 / 2.5), 4)       # seconds -> 0..1
def hz(f):    return round(math.log(f / 20.0) / math.log(1000.0), 4)              # cutoff Hz -> 0..1
def lfo(f):   return round(math.log(f / 0.05) / math.log(400.0), 4)               # LFO Hz -> 0..1
def glide(s): return round(math.sqrt(s / 0.5), 4)
def pdec(s):  return round(math.sqrt(max(s - 0.002, 0)), 4)
def master(db): return round(math.sqrt(10 ** (db / 20) / 2.0), 4)                 # output gain dB -> 0..1

def osc(wave="Sine", pitch=0, fine=0.0, shape=0.0, level=0.0):
    return {"wave": wave, "pitch": pitch, "fine": fine, "shape": shape, "level": level}

def preset(name, category, oscs, *, mode="LP24", cutoff=2000, reso=0.1, drive=0.0, envamt=0.0, keytrack=0.5, filter_on=True,
           amp=(0.002, 0.5, 0.8, 0.3), fenv=(0.0, 0.3, 0.0, 0.3), menv=(0.0, 0.4, 0.0, 0.3),
           lfo1=dict(rate=1.0, amount=0.0, target="Cutoff", shape="Sine", sync="Free"),
           lfo2=dict(rate=1.0, shape="Sine", sync="Free"), mods=(), macros=(0, 0, 0, 0),
           uni=(1, 0.1, 0.5), mono=False, glide_s=0.0, pitch_env=(0.0, 0.05),
           vel=(0.4, 0.2), fx=dict(), gain_db=0.0):
    oscs = [dict(o) for o in oscs] + [osc()] * (4 - len(oscs))
    if gain_db > 6.0:   # master tops out at +6 dB: put the rest into the oscillator levels
        mult = 10 ** ((gain_db - 6.0) / 20)
        for o in oscs: o["level"] = round(min(1.0, o["level"] * mult), 3)
        gain_db = 6.0
    f = dict(reverb=0.0, reverbSize=0.5, delay=0.0, chorus=0.0, distortion=0.0, mix=0.5, lowCut=150, monoBass=0)
    f.update(fx)
    l1 = dict(rate=1.0, amount=0.0, target="Cutoff", shape="Sine", sync="Free"); l1.update(lfo1)
    l2 = dict(rate=1.0, shape="Sine", sync="Free"); l2.update(lfo2)
    return {
        "name": name, "category": category, "oscillators": oscs,
        "filter": {"mode": mode, "cutoff": hz(cutoff), "resonance": reso, "drive": drive, "envAmount": envamt,
                   "keytrack": keytrack, "enabled": filter_on},
        "ampEnvelope": {"attack": env(amp[0]), "decay": env(amp[1]), "sustain": amp[2], "release": env(amp[3])},
        "env2": {"attack": env(fenv[0]), "decay": env(fenv[1]), "sustain": fenv[2], "release": env(fenv[3])},
        "env3": {"attack": env(menv[0]), "decay": env(menv[1]), "sustain": menv[2], "release": env(menv[3])},
        "lfo": {"rate": lfo(l1["rate"]), "amount": l1["amount"], "target": l1["target"], "shape": l1["shape"], "sync": l1["sync"]},
        "lfo2": {"rate": lfo(l2["rate"]), "shape": l2["shape"], "sync": l2["sync"]},
        "mod": [{"src": s, "dst": d, "amount": a} for s, d, a in mods],
        "macros": list(macros),
        "arp": {"enabled": False, "rate": "1/16", "octaves": 1},
        "fx": f, "master": master(gain_db),
        "unison": {"voices": uni[0], "detune": uni[1], "width": uni[2]},
        "velocity": {"toAmp": vel[0], "toCutoff": vel[1]},
        "mono": mono, "glide": glide(glide_s),
        "pitchEnv": {"amount": pitch_env[0], "decay": pdec(pitch_env[1])},
    }

PUMP = dict(rate=1.0, amount=0.55, target="Volume", shape="Saw", sync="1/4")   # sidechain-style pump on every beat

def deep_house():
    C = "Deep House"
    sidechain = dict(rate=1.0, amount=0.6, target="Volume", shape="Saw", sync="1/4")   # ducks on every kick
    return [
        # ---------------- BASS: the heart of deep house ----------------
        # 1. Bouncy deep bass: round sub + short filtered saw "knock" on top
        preset("DH Bouncy Deep Bass", C,
               [osc("Sine", 0, level=0.75), osc("Saw", 0, 0.04, level=0.45), osc("Square", 12, shape=0.25, level=0.12)],
               mode="Ladder", cutoff=320, reso=0.32, drive=0.3, envamt=0.5, keytrack=0.6,
               amp=(0.001, 0.32, 0.55, 0.08), fenv=(0.0, 0.16, 0.0, 0.1), mono=True, glide_s=0.03,
               pitch_env=(2.0, 0.02), vel=(0.3, 0.3), fx=dict(distortion=0.15), gain_db=-0.5,
               mods=[("Macro 1", "Cutoff", 0.45), ("Macro 2", "Drive", 0.6)]),
        # 2. M1-style organ bass (classic house organ, rounded)
        preset("DH M1 Organ Bass", C,
               [osc("Sine", 0, level=0.7), osc("Sine", 12, level=0.45), osc("Sine", 19, level=0.22), osc("Square", -12, shape=0.0, level=0.18)],
               cutoff=1400, reso=0.08, envamt=0.25, amp=(0.001, 0.28, 0.35, 0.07), fenv=(0.0, 0.12, 0.0, 0.1),
               mono=True, vel=(0.35, 0.2), fx=dict(chorus=0.12, distortion=0.08), gain_db=2.0,
               mods=[("Macro 1", "Cutoff", 0.4)]),
        # 3. Rubber pump bass: square + sub, ducks with the kick like a sidechained bass
        preset("DH Rubber Pump Bass", C,
               [osc("Square", 0, shape=0.35, level=0.5), osc("Sine", 0, level=0.7), osc("Saw", 12, 0.05, level=0.08)],
               mode="Ladder", cutoff=420, reso=0.4, drive=0.35, envamt=0.4, keytrack=0.5,
               amp=(0.001, 0.4, 0.75, 0.1), fenv=(0.0, 0.2, 0.15, 0.1), lfo1=dict(sidechain, amount=0.45), mono=True, glide_s=0.02,
               vel=(0.3, 0.25), fx=dict(distortion=0.12), gain_db=5.5,
               mods=[("Macro 1", "Cutoff", 0.45), ("Macro 2", "Resonance", 0.4)]),
        # 4. Deep reese: two detuned saws through a dark ladder, slow movement, sub underneath
        preset("DH Deep Reese Bass", C,
               [osc("Saw", 0, -0.12, level=0.45), osc("Saw", 0, 0.12, level=0.45), osc("Sine", 0, level=0.6)],
               mode="Ladder", cutoff=520, reso=0.3, drive=0.4, envamt=0.2,
               amp=(0.002, 0.6, 0.85, 0.12), fenv=(0.0, 0.4, 0.3, 0.2), lfo2=dict(rate=0.3, shape="Triangle"),
               mods=[("LFO 2", "Cutoff", 0.12), ("Macro 1", "Cutoff", 0.4)], mono=True, glide_s=0.04,
               uni=(1, 0.1, 0.3), fx=dict(distortion=0.18, chorus=0.1), gain_db=-3.0),
        # 5. Garage knock bass: FM sine with a pitch drop - short, punchy, very "bouncy"
        preset("DH Knock FM Bass", C,
               [osc("Sine", 0, shape=0.0, level=0.8), osc("Sine", 12, shape=0.0, level=0.15)],
               filter_on=False, amp=(0.001, 0.25, 0.35, 0.06), menv=(0.0, 0.09, 0.0, 0.05),
               mods=[("Env 3", "Osc 1 Shape", 0.7), ("Velocity", "Osc 1 Shape", 0.2), ("Macro 1", "Osc 1 Shape", 0.5)],
               pitch_env=(7.0, 0.025), mono=True, vel=(0.3, 0.0), fx=dict(distortion=0.18), gain_db=3.5),

        # ---------------- PLUCK ----------------
        # 6. Deep plucked chord stab: warm, short, with reverb + delay space
        preset("DH Velvet Chord Stab", C,
               [osc("Saw", 0, -0.06, level=0.5), osc("Saw", 0, 0.07, level=0.5), osc("Square", -12, shape=0.3, level=0.22)],
               cutoff=650, reso=0.22, envamt=0.45, keytrack=0.4, amp=(0.001, 0.42, 0.0, 0.35),
               fenv=(0.0, 0.22, 0.0, 0.25), uni=(3, 0.12, 0.7), vel=(0.4, 0.35),
               fx=dict(reverb=0.3, reverbSize=0.55, delay=0.22, chorus=0.25, mix=0.5, lowCut=250), gain_db=-3.5,
               mods=[("Macro 1", "Cutoff", 0.5), ("Macro 2", "Resonance", 0.4)]),
        # 7. Glass pluck: bell-like FM attack over a soft body
        preset("DH Glass Pluck", C,
               [osc("Sine", 0, shape=0.0, level=0.55), osc("Triangle", 12, level=0.25), osc("Sine", 24, level=0.06)],
               cutoff=3000, reso=0.1, envamt=0.3, amp=(0.001, 0.5, 0.0, 0.4), fenv=(0.0, 0.25, 0.0, 0.3),
               menv=(0.0, 0.12, 0.0, 0.1), mods=[("Env 3", "Osc 1 Shape", 0.55), ("Velocity", "Osc 1 Shape", 0.25)],
               vel=(0.5, 0.3), fx=dict(reverb=0.32, reverbSize=0.55, delay=0.25, chorus=0.15, mix=0.5, lowCut=300), gain_db=-4.0),

        # ---------------- RISING ARPS (turn Macro 1 up - or automate it - to open them) ----------------
        # 8. Rising saw arp: starts dark and thin, Macro 1 opens filter, resonance and space
        dict(preset("DH Rising Arp", C,
               [osc("Saw", 0, -0.05, level=0.5), osc("Saw", 12, 0.05, level=0.25), osc("Square", -12, shape=0.3, level=0.2)],
               cutoff=200, reso=0.3, envamt=0.3, amp=(0.001, 0.22, 0.0, 0.18), fenv=(0.0, 0.12, 0.0, 0.1),
               uni=(2, 0.1, 0.7), fx=dict(reverb=0.25, reverbSize=0.55, delay=0.25, chorus=0.1, mix=0.5, lowCut=250), gain_db=2.0,
               mods=[("Macro 1", "Cutoff", 1.0), ("Macro 1", "Resonance", 0.35), ("Macro 1", "Detune", 0.3), ("Macro 1", "Volume", 0.35)]),
             arp={"enabled": True, "rate": "1/16", "octaves": 2}),
        # 9. Rising glass arp: soft sine/triangle arp that blooms with Macro 1
        dict(preset("DH Rising Glass Arp", C,
               [osc("Wavetable", 0, shape=0.05, level=0.5), osc("Sine", 12, shape=0.1, level=0.3), osc("Sine", 19, level=0.08)],
               cutoff=450, reso=0.2, envamt=0.3, amp=(0.001, 0.3, 0.0, 0.25), fenv=(0.0, 0.15, 0.0, 0.1),
               fx=dict(reverb=0.3, reverbSize=0.6, delay=0.3, mix=0.5, lowCut=300), gain_db=0.0,
               mods=[("Macro 1", "Cutoff", 0.9), ("Macro 1", "Osc 1 Shape", 0.8), ("Macro 1", "Osc 2 Shape", 0.6), ("Macro 1", "Volume", 0.3)]),
             arp={"enabled": True, "rate": "1/16", "octaves": 2}),

        # ---------------- INTERESTING ----------------
        # 10. Vocal chop lead through the formant filter: the "oh-ah" voice of melodic deep house
        preset("DH Vocal Chop Lead", C,
               [osc("Saw", 0, level=0.6), osc("Square", 0, 0.08, shape=0.2, level=0.35), osc("Noise", 0, shape=0.6, level=0.04)],
               mode="Formant", cutoff=520, reso=0.55, envamt=0.32, amp=(0.005, 0.3, 0.75, 0.18), fenv=(0.03, 0.35, 0.45, 0.3),
               lfo1=dict(rate=5.2, amount=0.05, target="Pitch"), mono=True, glide_s=0.05,
               fx=dict(reverb=0.3, reverbSize=0.55, delay=0.25, chorus=0.15, mix=0.5, lowCut=250), gain_db=-2.0,
               mods=[("Macro 1", "Cutoff", 0.5)]),
        # 11. Warm electric piano chords with chorus (the "interesting" piano; the grand piano comes with the piano engine)
        preset("DH Warm Rhodes Keys", C,
               [osc("Sine", 0, shape=0.38, level=0.65), osc("Triangle", 12, level=0.18), osc("Saw", 0, 0.05, level=0.1)],
               cutoff=2600, reso=0.05, envamt=0.18, amp=(0.003, 1.4, 0.35, 0.45), fenv=(0.0, 0.6, 0.2, 0.4),
               menv=(0.0, 0.25, 0.0, 0.2), mods=[("Env 3", "Osc 1 Shape", 0.35), ("Velocity", "Osc 1 Shape", 0.2)],
               vel=(0.55, 0.3), fx=dict(reverb=0.28, reverbSize=0.5, chorus=0.45, mix=0.5, lowCut=200), gain_db=-6.0),

        # ================= batch 2: more bass styles + plucks =================
        # 12. Acid-touched deep bass: resonant ladder with a squelchy envelope (303 flavour, kept deep)
        preset("DH Acid Deep Bass", C,
               [osc("Saw", 0, level=0.6), osc("Sine", 0, level=0.55)],
               mode="Ladder", cutoff=300, reso=0.62, drive=0.4, envamt=0.5, keytrack=0.4,
               amp=(0.001, 0.3, 0.6, 0.08), fenv=(0.0, 0.18, 0.05, 0.1), mono=True, glide_s=0.06,
               vel=(0.3, 0.5), fx=dict(distortion=0.15, delay=0.08, mix=0.4), gain_db=1.0,
               mods=[("Macro 1", "Cutoff", 0.45), ("Macro 2", "Resonance", 0.35)]),
        # 13. Octave-jump bass: every note gets a short octave-up blip on top of the sub (very bouncy)
        preset("DH Octave Jump Bass", C,
               [osc("Sine", 0, level=0.7), osc("Square", 12, shape=0.3, level=0.3), osc("Saw", 0, 0.03, level=0.25)],
               cutoff=650, reso=0.2, drive=0.25, envamt=0.35, amp=(0.001, 0.3, 0.5, 0.07), fenv=(0.0, 0.1, 0.0, 0.08),
               menv=(0.0, 0.08, 0.0, 0.05), mods=[("Env 3", "Osc 2 Level", 0.9), ("Macro 1", "Cutoff", 0.4)],
               mono=True, vel=(0.3, 0.3), fx=dict(distortion=0.1), gain_db=-0.5),
        # 14. Analog round bass: one fat square + sub through a 4-pole, like a classic mono synth
        preset("DH Analog Round Bass", C,
               [osc("Square", 0, shape=0.15, level=0.55), osc("Sine", -12, level=0.25), osc("Sine", 0, level=0.4)],
               mode="Ladder", cutoff=380, reso=0.18, drive=0.45, envamt=0.3, amp=(0.001, 0.5, 0.8, 0.09), fenv=(0.0, 0.25, 0.2, 0.1),
               mono=True, glide_s=0.03, vel=(0.25, 0.25), fx=dict(distortion=0.12), gain_db=0.0,
               mods=[("Macro 1", "Cutoff", 0.45)]),
        # 15. Groove wobble bass: the filter moves in 1/8 notes on its own
        preset("DH Groove Wobble Bass", C,
               [osc("Saw", 0, -0.05, level=0.5), osc("Saw", 0, 0.05, level=0.4), osc("Sine", 0, level=0.6)],
               mode="Ladder", cutoff=280, reso=0.35, drive=0.35, envamt=0.2, amp=(0.001, 0.5, 0.8, 0.1), fenv=(0.0, 0.2, 0.2, 0.1),
               lfo1=dict(rate=1.0, amount=0.35, target="Cutoff", shape="Triangle", sync="1/8"), mono=True,
               vel=(0.3, 0.2), fx=dict(distortion=0.15), gain_db=-2.0, mods=[("Macro 1", "Cutoff", 0.4)]),
        # 16. Soft sub pluck: the "radio deep house" bass - short, warm, round, sits under vocals
        preset("DH Soft Sub Pluck Bass", C,
               [osc("Triangle", 0, level=0.6), osc("Sine", 0, level=0.6), osc("Sine", 12, level=0.12)],
               cutoff=900, reso=0.1, envamt=0.25, amp=(0.001, 0.26, 0.2, 0.08), fenv=(0.0, 0.1, 0.0, 0.08),
               mono=True, vel=(0.35, 0.2), fx=dict(chorus=0.05), gain_db=6.0),
        # 17. Dirty garage bass: driven saw/square with a growl, still deep
        preset("DH Dirty Garage Bass", C,
               [osc("Saw", 0, level=0.5), osc("Square", 0, 0.1, shape=0.4, level=0.35), osc("Sine", 0, level=0.55)],
               mode="Ladder", cutoff=450, reso=0.3, drive=0.7, envamt=0.35, amp=(0.001, 0.35, 0.6, 0.08), fenv=(0.0, 0.15, 0.1, 0.08),
               mono=True, glide_s=0.02, vel=(0.3, 0.3), fx=dict(distortion=0.35), gain_db=-2.0,
               mods=[("Macro 1", "Cutoff", 0.4), ("Macro 2", "Drive", 0.4)]),
        # 18. Deep marimba pluck: wooden, round, melodic
        preset("DH Deep Marimba Pluck", C,
               [osc("Sine", 0, shape=0.0, level=0.6), osc("Sine", 24, level=0.1), osc("Triangle", 12, level=0.15)],
               cutoff=2400, reso=0.05, envamt=0.2, amp=(0.001, 0.35, 0.0, 0.3), fenv=(0.0, 0.2, 0.0, 0.2),
               menv=(0.0, 0.05, 0.0, 0.05), mods=[("Env 3", "Osc 1 Shape", 0.5), ("Velocity", "Osc 1 Shape", 0.2)],
               vel=(0.5, 0.2), fx=dict(reverb=0.28, reverbSize=0.5, delay=0.22, mix=0.5, lowCut=250), gain_db=-2.0),
        # 19. Supersaw house pluck: big, wide, bright - the festival side of deep house
        preset("DH Wide Saw Pluck", C,
               [osc("Supersaw", 0, shape=0.25, level=0.45), osc("Saw", -12, 0.04, level=0.25)],
               cutoff=800, reso=0.2, envamt=0.45, amp=(0.001, 0.3, 0.0, 0.3), fenv=(0.0, 0.18, 0.0, 0.2),
               vel=(0.4, 0.35), fx=dict(reverb=0.3, reverbSize=0.6, delay=0.25, chorus=0.15, mix=0.5, lowCut=300), gain_db=1.5,
               mods=[("Macro 1", "Cutoff", 0.5)]),
        # 20. Kalimba key pluck: bright FM tine, very musical for melodies
        preset("DH Kalimba Key Pluck", C,
               [osc("Sine", 0, shape=0.0, level=0.55), osc("Sine", 12, shape=0.3, level=0.2), osc("Noise", 0, shape=0.3, level=0.03)],
               filter_on=False, amp=(0.001, 0.5, 0.0, 0.35), menv=(0.0, 0.06, 0.0, 0.05),
               mods=[("Env 3", "Osc 1 Shape", 0.7), ("Env 3", "Osc 3 Level", 1.0), ("Velocity", "Osc 1 Shape", 0.25)],
               vel=(0.5, 0.0), fx=dict(reverb=0.3, reverbSize=0.5, delay=0.25, mix=0.5, lowCut=300), gain_db=-0.2),

        # ================= batch 3: pumping, wide, high-quality basses (sub stays mono) =================
        # Wide = unison saws/squares on top, a single clean sine sub, everything under 120 Hz summed to mono.
        # 21. Rubber Pump, widened: the favourite, now with a stereo top
        preset("DH Wide Rubber Pump Bass", C,
               [osc("Square", 0, shape=0.35, level=0.5), osc("Sine", 0, level=0.7), osc("Saw", 12, 0.05, level=0.12)],
               mode="Ladder", cutoff=420, reso=0.4, drive=0.35, envamt=0.4, amp=(0.001, 0.4, 0.75, 0.1),
               fenv=(0.0, 0.2, 0.15, 0.1), lfo1=dict(sidechain, amount=0.45), uni=(4, 0.14, 0.95), mono=True, glide_s=0.02,
               vel=(0.3, 0.25), fx=dict(distortion=0.12, chorus=0.12, monoBass=120), gain_db=7.3,
               mods=[("Macro 1", "Cutoff", 0.45), ("Macro 2", "Resonance", 0.4)]),
        # 22. Deep velvet bass: round sub + soft wide saw knock, pumping
        preset("DH Velvet Pump Bass", C,
               [osc("Sine", 0, level=0.75), osc("Saw", 0, 0.03, level=0.5), osc("Triangle", 12, level=0.1)],
               mode="Ladder", cutoff=340, reso=0.3, drive=0.3, envamt=0.45, keytrack=0.6, amp=(0.001, 0.35, 0.65, 0.09),
               fenv=(0.0, 0.17, 0.05, 0.1), lfo1=dict(sidechain, amount=0.5), uni=(5, 0.12, 1.0), mono=True, glide_s=0.03,
               pitch_env=(2.0, 0.02), vel=(0.3, 0.3), fx=dict(distortion=0.14, monoBass=120), gain_db=7.0,
               mods=[("Macro 1", "Cutoff", 0.45), ("Macro 2", "Drive", 0.6)]),
        # 23. Wide pump reese: two detuned saw stacks, slow movement, pumping
        preset("DH Wide Pump Reese", C,
               [osc("Saw", 0, -0.1, level=0.4), osc("Saw", 0, 0.1, level=0.4), osc("Sine", 0, level=0.7)],
               mode="Ladder", cutoff=560, reso=0.3, drive=0.4, envamt=0.2, amp=(0.002, 0.6, 0.85, 0.12), fenv=(0.0, 0.4, 0.3, 0.2),
               lfo1=dict(sidechain, amount=0.5), lfo2=dict(rate=0.3, shape="Triangle"), mods=[("LFO 2", "Cutoff", 0.12), ("Macro 1", "Cutoff", 0.4)],
               uni=(5, 0.18, 1.0), mono=True, glide_s=0.04, fx=dict(distortion=0.18, chorus=0.2, monoBass=120), gain_db=1.8),
        # 24. Organ pump bass: M1-style organ, chorused wide, ducking with the kick
        preset("DH Wide Organ Pump Bass", C,
               [osc("Sine", 0, level=0.7), osc("Triangle", 12, level=0.4), osc("Triangle", 19, level=0.18), osc("Square", 12, shape=0.0, level=0.1)],
               cutoff=1500, reso=0.08, envamt=0.25, amp=(0.001, 0.3, 0.45, 0.08), fenv=(0.0, 0.12, 0.0, 0.1),
               lfo1=dict(sidechain, amount=0.45), uni=(3, 0.1, 0.9), mono=True, vel=(0.35, 0.2),
               fx=dict(chorus=0.35, distortion=0.08, monoBass=130), gain_db=10.5, mods=[("Macro 1", "Cutoff", 0.4)]),

        # ---- with vibration ----
        # 25. Vibe bass: pumping, plus a 1/16 tremolo flutter on the top - the bass "vibrates" in the groove
        preset("DH Vibe Pump Bass", C,
               [osc("Sine", 0, level=0.75), osc("Square", 0, shape=0.3, level=0.4), osc("Saw", 12, 0.04, level=0.1)],
               mode="Ladder", cutoff=400, reso=0.35, drive=0.35, envamt=0.35, amp=(0.001, 0.5, 0.8, 0.1), fenv=(0.0, 0.2, 0.2, 0.1),
               lfo1=dict(sidechain, amount=0.45), lfo2=dict(rate=1.0, shape="Sine", sync="1/16"),
               mods=[("LFO 2", "Osc 2 Level", 0.6), ("LFO 2", "Cutoff", 0.08), ("Macro 1", "Cutoff", 0.4)],
               uni=(3, 0.12, 0.95), mono=True, glide_s=0.02, fx=dict(distortion=0.12, monoBass=120), gain_db=6.4),
        # 26. Rumble bass: the filter shivers in 1/16 triplets - dark, wide, alive
        preset("DH Rumble Wide Bass", C,
               [osc("Saw", 0, -0.06, level=0.45), osc("Saw", 0, 0.06, level=0.35), osc("Sine", 0, level=0.75)],
               mode="Ladder", cutoff=330, reso=0.42, drive=0.45, envamt=0.25, amp=(0.002, 0.6, 0.85, 0.12), fenv=(0.0, 0.3, 0.3, 0.15),
               lfo1=dict(sidechain, amount=0.4), lfo2=dict(rate=1.0, shape="Triangle", sync="1/16T"),
               mods=[("LFO 2", "Cutoff", 0.22), ("Macro 1", "Cutoff", 0.4)],
               uni=(3, 0.14, 1.0), mono=True, glide_s=0.03, fx=dict(distortion=0.2, monoBass=120), gain_db=5.0),
        # 27. Vibrato sub bass: long round sub with a slow vibrato that starts after the attack, wide top
        preset("DH Vibrato Sub Bass", C,
               [osc("Sine", 0, level=0.85), osc("Triangle", 12, level=0.18), osc("Saw", 12, 0.05, level=0.08)],
               cutoff=800, reso=0.1, envamt=0.15, amp=(0.002, 0.8, 0.85, 0.15), fenv=(0.0, 0.3, 0.4, 0.2),
               menv=(0.35, 0.5, 1.0, 0.2), lfo1=dict(sidechain, amount=0.4), lfo2=dict(rate=5.5, shape="Sine"),
               mods=[("LFO 2", "Pitch", 0.012), ("Env 3", "Osc 2 Level", 0.5)],
               uni=(3, 0.1, 0.9), mono=True, glide_s=0.05, fx=dict(distortion=0.1, monoBass=120), gain_db=3.0),
        # 28. Shake bass: 1/8 triangle shakes volume and filter - bouncy vibration, very groovy
        preset("DH Shake Groove Bass", C,
               [osc("Square", 0, shape=0.25, level=0.45), osc("Sine", 0, level=0.75), osc("Saw", 0, 0.08, level=0.2)],
               mode="Ladder", cutoff=380, reso=0.35, drive=0.3, envamt=0.3, amp=(0.001, 0.5, 0.8, 0.1), fenv=(0.0, 0.2, 0.2, 0.1),
               lfo1=dict(sidechain, amount=0.45), lfo2=dict(rate=1.0, shape="Triangle", sync="1/8"),
               mods=[("LFO 2", "Cutoff", 0.15), ("LFO 2", "Volume", 0.12), ("Macro 1", "Cutoff", 0.4)],
               uni=(4, 0.12, 0.95), mono=True, glide_s=0.02, fx=dict(distortion=0.12, monoBass=120), gain_db=6.0),

        # ================= batch 4: more bass styles, chords, piano (new piano engine), arps, plucks, keys =================
        # ---- bass ----
        preset("DH Funk Slap Bass", C,
               [osc("Square", 0, shape=0.2, level=0.5), osc("Sine", 0, level=0.7), osc("Saw", 12, level=0.1)],
               mode="Ladder", cutoff=600, reso=0.45, drive=0.3, envamt=0.45, amp=(0.001, 0.22, 0.3, 0.06), fenv=(0.0, 0.08, 0.0, 0.06),
               pitch_env=(5.0, 0.012), mono=True, vel=(0.4, 0.4), lfo1=dict(sidechain, amount=0.35),
               fx=dict(distortion=0.15, monoBass=120), gain_db=6.2, mods=[("Macro 1", "Cutoff", 0.4)]),
        preset("DH Electro Saw Bass", C,
               [osc("Saw", 0, -0.05, level=0.5), osc("Saw", 12, 0.05, level=0.2), osc("Sine", 0, level=0.7)],
               mode="Ladder", cutoff=700, reso=0.3, drive=0.5, envamt=0.4, amp=(0.001, 0.4, 0.7, 0.08), fenv=(0.0, 0.15, 0.1, 0.08),
               uni=(3, 0.12, 0.9), mono=True, glide_s=0.02, lfo1=dict(sidechain, amount=0.45),
               fx=dict(distortion=0.25, monoBass=120), gain_db=2.7, mods=[("Macro 1", "Cutoff", 0.45)]),
        preset("DH Detroit Square Bass", C,
               [osc("Square", 0, shape=0.0, level=0.55), osc("Square", -12, shape=0.4, level=0.25), osc("Sine", 0, level=0.5)],
               cutoff=500, reso=0.2, drive=0.3, envamt=0.3, amp=(0.001, 0.3, 0.6, 0.07), fenv=(0.0, 0.12, 0.05, 0.08),
               mono=True, vel=(0.3, 0.3), fx=dict(distortion=0.12, chorus=0.1, monoBass=120), gain_db=-0.3),
        preset("DH Upright Pluck Bass", C,
               [osc("Triangle", 0, level=0.7), osc("Sine", 0, level=0.5), osc("Noise", 0, shape=0.4, level=0.05)],
               cutoff=900, reso=0.15, envamt=0.35, amp=(0.001, 0.45, 0.15, 0.12), fenv=(0.0, 0.08, 0.0, 0.08),
               menv=(0.0, 0.02, 0.0, 0.02), mods=[("Env 3", "Osc 3 Level", 1.0)], pitch_env=(1.0, 0.03),
               mono=True, vel=(0.5, 0.3), fx=dict(reverb=0.1, reverbSize=0.3, mix=0.4, lowCut=300, monoBass=110), gain_db=0.3),
        preset("DH Fat Moog Bass", C,
               [osc("Saw", 0, -0.04, level=0.45), osc("Saw", 0, 0.04, level=0.45), osc("Square", -12, shape=0.0, level=0.3)],
               mode="Ladder", cutoff=300, reso=0.25, drive=0.5, envamt=0.45, amp=(0.001, 0.5, 0.75, 0.09), fenv=(0.0, 0.2, 0.1, 0.1),
               mono=True, glide_s=0.05, vel=(0.3, 0.3), fx=dict(distortion=0.15, monoBass=110), gain_db=-0.3,
               mods=[("Macro 1", "Cutoff", 0.45), ("Macro 2", "Resonance", 0.4)]),
        preset("DH Hollow Pump Bass", C,
               [osc("Square", 0, shape=0.85, level=0.5), osc("Sine", 0, level=0.7)],
               mode="Ladder", cutoff=520, reso=0.3, drive=0.3, envamt=0.3, amp=(0.001, 0.45, 0.7, 0.09), fenv=(0.0, 0.18, 0.1, 0.09),
               lfo1=dict(sidechain, amount=0.5), uni=(3, 0.1, 0.9), mono=True, fx=dict(distortion=0.1, chorus=0.15, monoBass=120), gain_db=4.2),

        # ---- piano (acoustic piano engine) ----
        preset("DH Grand Piano", C, [osc("Piano", 0, shape=0.55, level=0.85)],
               filter_on=False, amp=(0.001, 6.0, 1.0, 0.35), vel=(0.65, 0.0),
               fx=dict(reverb=0.18, reverbSize=0.45, mix=0.5, lowCut=150), gain_db=-4.7),
        preset("DH Soft Felt Piano", C, [osc("Piano", 0, shape=0.1, level=0.85)],
               cutoff=2600, reso=0.0, keytrack=0.6, amp=(0.002, 6.0, 1.0, 0.4), vel=(0.6, 0.2),
               fx=dict(reverb=0.3, reverbSize=0.55, mix=0.5, lowCut=200), gain_db=-9.1),
        preset("DH House Piano 90s", C, [osc("Piano", 0, shape=0.95, level=0.75), osc("Piano", 12, shape=0.6, level=0.25)],
               cutoff=7000, reso=0.05, amp=(0.001, 6.0, 1.0, 0.3), vel=(0.5, 0.1),
               fx=dict(reverb=0.22, reverbSize=0.45, chorus=0.2, mix=0.5, lowCut=200), gain_db=-6.9),
        preset("DH Dream Piano", C, [osc("Piano", 0, shape=0.4, level=0.75), osc("Triangle", 12, level=0.12), osc("Sine", 0, level=0.1)],
               cutoff=3500, reso=0.05, amp=(0.001, 6.0, 1.0, 0.8), menv=(0.6, 1.0, 1.0, 0.8),
               mods=[("Env 3", "Osc 2 Level", 1.0), ("Env 3", "Osc 3 Level", 1.0)],
               fx=dict(reverb=0.45, reverbSize=0.75, delay=0.2, chorus=0.2, mix=0.5, lowCut=250), gain_db=-13.7),

        # ---- chords ----
        preset("DH Dub Chords", C,
               [osc("Saw", 0, -0.05, level=0.45), osc("Square", 0, 0.05, shape=0.2, level=0.35), osc("Sine", -12, level=0.15)],
               cutoff=500, reso=0.25, envamt=0.35, amp=(0.001, 0.5, 0.0, 0.4), fenv=(0.0, 0.25, 0.0, 0.3),
               fx=dict(reverb=0.4, reverbSize=0.7, delay=0.4, chorus=0.15, mix=0.55, lowCut=300), gain_db=0.8,
               mods=[("Macro 1", "Cutoff", 0.5)]),
        preset("DH Lush Velvet Chords", C,
               [osc("Saw", 0, -0.08, level=0.4), osc("Saw", 0, 0.08, level=0.4), osc("Triangle", 12, level=0.12)],
               cutoff=1100, reso=0.12, envamt=0.15, amp=(0.02, 1.0, 0.7, 0.5), fenv=(0.0, 0.6, 0.4, 0.4),
               uni=(3, 0.1, 0.85), fx=dict(reverb=0.32, reverbSize=0.6, chorus=0.35, mix=0.5, lowCut=250), gain_db=-6.6,
               mods=[("Macro 1", "Cutoff", 0.45)]),
        preset("DH Organ Chords", C,
               [osc("Sine", 0, level=0.5), osc("Sine", 12, level=0.4), osc("Sine", 19, level=0.25), osc("Sine", 24, level=0.15)],
               filter_on=False, amp=(0.005, 0.5, 0.9, 0.15), lfo1=dict(rate=6.0, amount=0.15, target="Volume"),
               fx=dict(reverb=0.25, reverbSize=0.5, chorus=0.4, mix=0.5, lowCut=200), gain_db=-4.7),
        preset("DH Dusty Detroit Chords", C,
               [osc("Square", 0, shape=0.3, level=0.45), osc("Saw", 0, 0.06, level=0.3), osc("Noise", 0, shape=0.7, level=0.03)],
               cutoff=800, reso=0.18, drive=0.3, envamt=0.3, amp=(0.002, 0.7, 0.4, 0.4), fenv=(0.0, 0.3, 0.2, 0.3),
               fx=dict(reverb=0.3, reverbSize=0.6, delay=0.15, chorus=0.3, distortion=0.15, mix=0.5, lowCut=250), gain_db=-11.0),

        # ---- arps (Macro 1 = rise) ----
        dict(preset("DH Rising Pluck Arp", C,
               [osc("Saw", 0, level=0.45), osc("Square", 12, shape=0.3, level=0.2), osc("Sine", -12, level=0.2)],
               cutoff=250, reso=0.35, envamt=0.35, amp=(0.001, 0.18, 0.0, 0.15), fenv=(0.0, 0.1, 0.0, 0.1),
               fx=dict(reverb=0.25, reverbSize=0.55, delay=0.3, mix=0.5, lowCut=250), gain_db=0.7,
               mods=[("Macro 1", "Cutoff", 1.0), ("Macro 1", "Resonance", 0.3), ("Macro 1", "Volume", 0.35)]),
             arp={"enabled": True, "rate": "1/16", "octaves": 2}),
        dict(preset("DH Deep Pulse Arp", C,
               [osc("Square", 0, shape=0.6, level=0.5), osc("Sine", 0, level=0.3)],
               mode="Ladder", cutoff=300, reso=0.4, envamt=0.3, amp=(0.001, 0.2, 0.0, 0.15), fenv=(0.0, 0.12, 0.0, 0.1),
               lfo1=dict(sidechain, amount=0.35), fx=dict(reverb=0.2, reverbSize=0.5, delay=0.25, mix=0.5, lowCut=250), gain_db=6.3,
               mods=[("Macro 1", "Cutoff", 0.9), ("Macro 1", "Volume", 0.3)]),
             arp={"enabled": True, "rate": "1/8", "octaves": 2}),
        dict(preset("DH Bell Rise Arp", C,
               [osc("Sine", 0, shape=0.0, level=0.5), osc("Sine", 12, level=0.2), osc("Triangle", 24, level=0.05)],
               cutoff=1200, reso=0.1, envamt=0.2, amp=(0.001, 0.35, 0.0, 0.3), menv=(0.0, 0.1, 0.0, 0.1),
               mods=[("Env 3", "Osc 1 Shape", 0.5), ("Macro 1", "Osc 1 Shape", 0.6), ("Macro 1", "Cutoff", 0.7), ("Macro 1", "Volume", 0.3)],
               fx=dict(reverb=0.35, reverbSize=0.65, delay=0.3, mix=0.5, lowCut=300), gain_db=-2.2),
             arp={"enabled": True, "rate": "1/16", "octaves": 2}),
        dict(preset("DH Night Drive Arp", C,
               [osc("Saw", 0, -0.04, level=0.4), osc("Saw", 0, 0.04, level=0.4)],
               cutoff=350, reso=0.3, envamt=0.3, amp=(0.001, 0.2, 0.0, 0.15), fenv=(0.0, 0.1, 0.0, 0.1),
               uni=(2, 0.1, 0.8), fx=dict(reverb=0.25, reverbSize=0.6, delay=0.35, chorus=0.15, mix=0.5, lowCut=300), gain_db=5.8,
               mods=[("Macro 1", "Cutoff", 0.95), ("Macro 1", "Detune", 0.3), ("Macro 1", "Volume", 0.3)]),
             arp={"enabled": True, "rate": "1/16T", "octaves": 1}),

        # ---- plucks ----
        preset("DH Soft Nylon Pluck", C,
               [osc("Triangle", 0, level=0.55), osc("Saw", 0, 0.03, level=0.15), osc("Noise", 0, shape=0.3, level=0.03)],
               cutoff=1300, reso=0.1, envamt=0.35, amp=(0.001, 0.5, 0.0, 0.35), fenv=(0.0, 0.15, 0.0, 0.2),
               menv=(0.0, 0.01, 0.0, 0.01), mods=[("Env 3", "Osc 3 Level", 1.0)],
               vel=(0.5, 0.3), fx=dict(reverb=0.3, reverbSize=0.5, delay=0.2, chorus=0.15, mix=0.5, lowCut=250), gain_db=-1.8),
        preset("DH Deep Bell Pluck", C,
               [osc("Sine", 0, shape=0.0, level=0.55), osc("Sine", 19, level=0.12), osc("Triangle", 0, level=0.2)],
               cutoff=2500, reso=0.05, amp=(0.001, 0.8, 0.0, 0.5), menv=(0.0, 0.15, 0.0, 0.1),
               mods=[("Env 3", "Osc 1 Shape", 0.6), ("Velocity", "Osc 1 Shape", 0.2)],
               fx=dict(reverb=0.35, reverbSize=0.6, delay=0.25, mix=0.5, lowCut=250), gain_db=-6.3),
        preset("DH Muted Key Pluck", C,
               [osc("Square", 0, shape=0.1, level=0.4), osc("Sine", 0, level=0.4)],
               cutoff=700, reso=0.15, envamt=0.3, amp=(0.001, 0.18, 0.0, 0.15), fenv=(0.0, 0.08, 0.0, 0.08),
               fx=dict(reverb=0.22, reverbSize=0.45, delay=0.25, mix=0.5, lowCut=250), gain_db=-0.7),
        preset("DH Wide Chord Pluck", C,
               [osc("Saw", 0, -0.07, level=0.4), osc("Saw", 0, 0.07, level=0.4), osc("Triangle", 12, level=0.12)],
               cutoff=550, reso=0.2, envamt=0.45, amp=(0.001, 0.35, 0.0, 0.3), fenv=(0.0, 0.18, 0.0, 0.2),
               uni=(4, 0.12, 1.0), fx=dict(reverb=0.3, reverbSize=0.6, delay=0.25, chorus=0.2, mix=0.5, lowCut=300), gain_db=2.2,
               mods=[("Macro 1", "Cutoff", 0.5)]),

        # ---- keys ----
        preset("DH Rhodes Tine Keys", C,
               [osc("Sine", 0, shape=0.3, level=0.65), osc("Sine", 12, shape=0.0, level=0.12), osc("Triangle", 0, level=0.1)],
               cutoff=3000, reso=0.05, amp=(0.002, 1.6, 0.3, 0.45), menv=(0.0, 0.18, 0.0, 0.15),
               mods=[("Env 3", "Osc 1 Shape", 0.45), ("Env 3", "Osc 2 Level", 0.8), ("Velocity", "Osc 1 Shape", 0.25)],
               lfo1=dict(rate=4.5, amount=0.08, target="Volume"),
               vel=(0.6, 0.3), fx=dict(reverb=0.25, reverbSize=0.5, chorus=0.4, mix=0.5, lowCut=200), gain_db=-4.1),
        preset("DH Wurli Keys", C,
               [osc("Square", 0, shape=0.15, level=0.35), osc("Sine", 0, shape=0.2, level=0.5)],
               cutoff=1800, reso=0.08, drive=0.3, envamt=0.2, amp=(0.002, 1.2, 0.35, 0.35), fenv=(0.0, 0.4, 0.3, 0.3),
               lfo1=dict(rate=5.5, amount=0.12, target="Volume"),
               vel=(0.6, 0.35), fx=dict(reverb=0.22, reverbSize=0.45, chorus=0.25, distortion=0.12, mix=0.5, lowCut=200), gain_db=-7.5),
        preset("DH Dusty Organ Keys", C,
               [osc("Sine", 0, level=0.45), osc("Square", 12, shape=0.0, level=0.15), osc("Sine", 19, level=0.2), osc("Noise", 0, shape=0.8, level=0.02)],
               cutoff=2200, reso=0.05, drive=0.2, amp=(0.004, 0.5, 0.85, 0.15), lfo1=dict(rate=6.5, amount=0.12, target="Volume"),
               fx=dict(reverb=0.25, reverbSize=0.5, chorus=0.35, distortion=0.1, mix=0.5, lowCut=200), gain_db=-6.9),
        preset("DH Glass EP Keys", C,
               [osc("Sine", 0, shape=0.15, level=0.55), osc("Sine", 24, level=0.06), osc("Triangle", 12, level=0.12)],
               cutoff=4000, reso=0.05, amp=(0.002, 1.4, 0.3, 0.5), menv=(0.0, 0.1, 0.0, 0.1),
               mods=[("Env 3", "Osc 2 Level", 1.0), ("Env 3", "Osc 1 Shape", 0.4)],
               vel=(0.55, 0.2), fx=dict(reverb=0.32, reverbSize=0.6, delay=0.15, chorus=0.35, mix=0.5, lowCut=200), gain_db=-6.0),
    ]


def emotional():
    """Emotional: warm, dreamy, heart-broken, beautiful. Soft attacks, no harsh top, lots of air.
    Focus: warm pads, beautiful plucks, light chords, dream keys."""
    C = "Emotional"
    space = dict(reverb=0.48, reverbSize=0.82, delay=0.22, chorus=0.35, mix=0.5, lowCut=280)
    tape = dict(rate=0.35, shape="Sine")            # slow tape wow: a gentle, nostalgic pitch drift
    return [
        # ======================= WARM PADS =======================
        preset("EMO First Love Pad", C,
               [osc("Saw", 0, -0.07, level=0.32), osc("Saw", 0, 0.07, level=0.32), osc("Triangle", 12, level=0.14), osc("Sine", -12, level=0.12)],
               cutoff=950, reso=0.08, envamt=0.08, amp=(0.9, 1.0, 0.92, 2.2), fenv=(1.2, 1.0, 0.85, 1.5),
               lfo2=dict(rate=0.09, shape="Sine"), mods=[("LFO 2", "Cutoff", 0.12), ("Macro 1", "Cutoff", 0.45)],
               uni=(4, 0.12, 0.95), fx=space, gain_db=-5.6),
        preset("EMO Heartbreak Pad", C,
               [osc("Wavetable", 0, shape=0.25, level=0.4), osc("Saw", 0, 0.08, level=0.22), osc("Sine", 12, level=0.08)],
               cutoff=1300, reso=0.12, amp=(1.2, 1.0, 0.9, 2.5), lfo1=dict(rate=0.35, amount=0.012, target="Pitch"),
               lfo2=dict(rate=0.07, shape="Triangle"), mods=[("LFO 2", "Osc 1 Shape", 0.25), ("LFO 2", "Cutoff", 0.1)],
               uni=(3, 0.1, 0.9), fx=dict(space, reverb=0.52), gain_db=-2.8),
        preset("EMO Golden Hour Pad", C,
               [osc("Saw", 0, -0.05, level=0.3), osc("Saw", 12, 0.05, level=0.12), osc("Triangle", 0, level=0.3), osc("Noise", 0, shape=0.85, level=0.015)],
               cutoff=1250, reso=0.06, amp=(0.7, 1.0, 0.9, 2.0), lfo2=dict(rate=0.12, shape="Sine"),
               mods=[("LFO 2", "Cutoff", 0.1), ("LFO 2", "Volume", 0.05)], uni=(4, 0.1, 1.0), fx=space, gain_db=-4.5),
        preset("EMO Midnight Tears Pad", C,
               [osc("Saw", 0, -0.09, level=0.3), osc("Saw", 0, 0.09, level=0.3), osc("Sine", -12, level=0.15)],
               mode="Ladder", cutoff=520, reso=0.18, amp=(1.0, 1.0, 0.9, 2.5), lfo1=dict(tape, amount=0.01, target="Pitch"),
               lfo2=dict(rate=0.06, shape="Sine"), mods=[("LFO 2", "Cutoff", 0.15), ("Macro 1", "Cutoff", 0.5)],
               uni=(3, 0.12, 0.95), fx=dict(space, reverb=0.55, reverbSize=0.9), gain_db=-5.1),
        preset("EMO Angel Choir Pad", C,
               [osc("Saw", 0, -0.05, level=0.38), osc("Saw", 0, 0.05, level=0.38), osc("Noise", 0, shape=0.6, level=0.025)],
               mode="Formant", cutoff=440, reso=0.42, amp=(0.9, 1.0, 0.9, 2.2), lfo2=dict(rate=0.08, shape="Triangle"),
               mods=[("LFO 2", "Cutoff", 0.18)], lfo1=dict(rate=4.5, amount=0.015, target="Pitch"),
               uni=(5, 0.1, 1.0), fx=dict(space, reverb=0.55, reverbSize=0.9, chorus=0.3), gain_db=-3.3),
        preset("EMO Warm Blanket Pad", C,
               [osc("Triangle", 0, level=0.45), osc("Triangle", 12, 0.04, level=0.2), osc("Sine", 0, level=0.25)],
               cutoff=2000, reso=0.0, amp=(0.6, 1.0, 0.95, 2.0), lfo2=dict(rate=0.15, shape="Sine"),
               mods=[("LFO 2", "Volume", 0.06)], uni=(3, 0.12, 0.9), fx=dict(space, chorus=0.45), gain_db=-7.5),
        preset("EMO Memories Tape Pad", C,
               [osc("Saw", 0, level=0.32), osc("Square", 0, 0.06, shape=0.3, level=0.2), osc("Noise", 0, shape=0.9, level=0.02)],
               cutoff=1200, reso=0.1, drive=0.2, amp=(0.8, 1.0, 0.9, 2.0), lfo1=dict(tape, amount=0.018, target="Pitch"),
               lfo2=dict(rate=0.1, shape="Triangle"), mods=[("LFO 2", "Cutoff", 0.12)],
               uni=(3, 0.1, 0.9), fx=dict(space, chorus=0.45, distortion=0.08), gain_db=-7.8),
        preset("EMO Lost In You Pad", C,
               [osc("Supersaw", 0, shape=0.12, level=0.3), osc("Sine", 12, level=0.1), osc("Sine", 19, level=0.04)],
               cutoff=1050, reso=0.08, amp=(1.4, 1.0, 0.9, 3.0), fenv=(2.0, 1.0, 0.9, 2.0), envamt=0.1,
               lfo2=dict(rate=0.05, shape="Sine"), mods=[("LFO 2", "Cutoff", 0.15), ("Macro 1", "Cutoff", 0.4)],
               fx=dict(space, reverb=0.58, reverbSize=0.92, delay=0.28), gain_db=-5.2),

        # ======================= BEAUTIFUL PLUCKS =======================
        preset("EMO Teardrop Pluck", C,
               [osc("Triangle", 0, level=0.5), osc("Sine", 12, shape=0.15, level=0.25), osc("Saw", 0, 0.04, level=0.08)],
               cutoff=1000, reso=0.1, envamt=0.28, amp=(0.003, 0.7, 0.0, 0.8), fenv=(0.0, 0.25, 0.0, 0.3),
               vel=(0.5, 0.3), fx=dict(space, delay=0.32), gain_db=1.7, mods=[("Macro 1", "Cutoff", 0.45)]),
        preset("EMO Felt Heart Pluck", C,
               [osc("Piano", 0, shape=0.02, level=0.75), osc("Sine", 12, level=0.04)],
               cutoff=1500, reso=0.0, amp=(0.003, 1.2, 0.0, 0.9), vel=(0.55, 0.2),
               fx=dict(space, delay=0.3, chorus=0.15), gain_db=0.7),
        preset("EMO Music Box Pluck", C,
               [osc("Sine", 12, shape=0.0, level=0.45), osc("Sine", 24, level=0.06), osc("Triangle", 0, level=0.12)],
               cutoff=3500, reso=0.0, amp=(0.002, 1.1, 0.0, 1.0), menv=(0.0, 0.08, 0.0, 0.05),
               mods=[("Env 3", "Osc 1 Shape", 0.3)], lfo1=dict(rate=4.0, amount=0.006, target="Pitch"),
               fx=dict(space, delay=0.3), gain_db=-1.2),
        preset("EMO Soft Harp Pluck", C,
               [osc("Triangle", 0, level=0.5), osc("Sine", 12, level=0.18), osc("Noise", 0, shape=0.3, level=0.02)],
               cutoff=1800, reso=0.05, envamt=0.2, amp=(0.002, 1.2, 0.0, 1.0), fenv=(0.0, 0.2, 0.0, 0.3),
               menv=(0.0, 0.01, 0.0, 0.01), mods=[("Env 3", "Osc 3 Level", 1.0)],
               vel=(0.5, 0.2), fx=dict(space, delay=0.18), gain_db=-0.7),
        preset("EMO Glass Rain Pluck", C,
               [osc("Sine", 0, shape=0.0, level=0.45), osc("Triangle", 12, level=0.15), osc("Sine", 19, level=0.05)],
               cutoff=2400, reso=0.05, amp=(0.002, 0.8, 0.0, 0.9), menv=(0.0, 0.1, 0.0, 0.1),
               mods=[("Env 3", "Osc 1 Shape", 0.35), ("Velocity", "Osc 1 Shape", 0.15)],
               fx=dict(space, delay=0.4, reverb=0.52), gain_db=0.1),
        preset("EMO Lullaby Pluck", C,
               [osc("Square", 0, shape=0.4, level=0.25), osc("Triangle", 0, level=0.35), osc("Sine", 12, level=0.12)],
               cutoff=900, reso=0.05, envamt=0.25, amp=(0.005, 0.8, 0.0, 0.9), fenv=(0.0, 0.3, 0.0, 0.4),
               lfo1=dict(tape, amount=0.008, target="Pitch"), fx=dict(space, delay=0.3, chorus=0.4), gain_db=1.1),

        # ======================= LIGHT CHORDS =======================
        preset("EMO Light Chords", C,
               [osc("Triangle", 0, level=0.4), osc("Saw", 0, 0.05, level=0.15), osc("Sine", 12, level=0.12)],
               cutoff=1700, reso=0.05, envamt=0.12, amp=(0.03, 1.2, 0.55, 1.0), fenv=(0.0, 0.6, 0.4, 0.6),
               uni=(2, 0.1, 0.8), fx=dict(space, delay=0.15), gain_db=-1.6),
        preset("EMO Sunset Chords", C,
               [osc("Saw", 0, -0.06, level=0.3), osc("Saw", 0, 0.06, level=0.3), osc("Triangle", 12, level=0.12)],
               cutoff=1200, reso=0.08, envamt=0.12, amp=(0.05, 1.5, 0.6, 1.2), fenv=(0.0, 0.8, 0.45, 0.8),
               uni=(3, 0.1, 0.9), fx=dict(space, chorus=0.4), gain_db=-2.0, mods=[("Macro 1", "Cutoff", 0.4)]),
        preset("EMO Airy Felt Chords", C,
               [osc("Piano", 0, shape=0.05, level=0.7), osc("Triangle", 12, level=0.06), osc("Noise", 0, shape=0.9, level=0.01)],
               cutoff=1900, reso=0.0, keytrack=0.5, amp=(0.004, 6.0, 1.0, 1.0), menv=(0.5, 1.0, 1.0, 1.0),
               mods=[("Env 3", "Osc 2 Level", 1.0)], vel=(0.6, 0.2), fx=dict(space, reverb=0.5), gain_db=-3.9),
        preset("EMO Soft Glow Chords", C,
               [osc("Wavetable", 0, shape=0.15, level=0.38), osc("Sine", 0, level=0.2), osc("Triangle", 12, level=0.1)],
               cutoff=1400, reso=0.05, envamt=0.1, amp=(0.04, 1.4, 0.6, 1.2), fenv=(0.0, 0.8, 0.5, 0.8),
               lfo2=dict(rate=0.12, shape="Sine"), mods=[("LFO 2", "Osc 1 Shape", 0.15)],
               uni=(3, 0.1, 0.9), fx=space, gain_db=-2.6),
        preset("EMO Distant Love Chords", C,
               [osc("Saw", 0, level=0.3), osc("Square", 0, 0.05, shape=0.25, level=0.2), osc("Sine", -12, level=0.1)],
               mode="Ladder", cutoff=650, reso=0.15, envamt=0.15, amp=(0.06, 1.6, 0.55, 1.5), fenv=(0.0, 0.8, 0.4, 1.0),
               lfo1=dict(tape, amount=0.01, target="Pitch"), uni=(3, 0.1, 0.9),
               fx=dict(space, reverb=0.55, reverbSize=0.9, delay=0.3), gain_db=-5.4),

        # ======================= DREAM KEYS =======================
        preset("EMO Dream Keys", C,
               [osc("Wavetable", 0, shape=0.2, level=0.45), osc("Sine", 12, level=0.15), osc("Triangle", 0, level=0.2)],
               cutoff=1400, reso=0.1, envamt=0.15, amp=(0.01, 1.5, 0.5, 0.9), fenv=(0.0, 0.8, 0.4, 0.6),
               lfo2=dict(rate=0.2, shape="Triangle"), mods=[("LFO 2", "Osc 1 Shape", 0.2)],
               fx=dict(space, reverb=0.45, delay=0.2), gain_db=-3.6),
        preset("EMO Soft Rhodes", C,
               [osc("Sine", 0, shape=0.3, level=0.6), osc("Triangle", 12, level=0.15), osc("Saw", 0, 0.05, level=0.06)],
               cutoff=2000, reso=0.05, envamt=0.15, amp=(0.004, 1.6, 0.35, 0.8), fenv=(0.0, 0.6, 0.2, 0.4),
               menv=(0.0, 0.25, 0.0, 0.2), mods=[("Env 3", "Osc 1 Shape", 0.3), ("Velocity", "Osc 1 Shape", 0.15)],
               lfo1=dict(rate=4.0, amount=0.06, target="Volume"), vel=(0.55, 0.25),
               fx=dict(space, reverb=0.4, chorus=0.4, delay=0.1), gain_db=-3.7),
        preset("EMO Lofi Heart Keys", C,
               [osc("Sine", 0, shape=0.25, level=0.55), osc("Triangle", 12, level=0.12), osc("Noise", 0, shape=0.95, level=0.015)],
               cutoff=2000, reso=0.05, drive=0.2, amp=(0.005, 1.5, 0.4, 0.8), menv=(0.0, 0.2, 0.0, 0.2),
               mods=[("Env 3", "Osc 1 Shape", 0.25)], lfo1=dict(tape, amount=0.015, target="Pitch"),
               fx=dict(space, chorus=0.45, distortion=0.1), gain_db=-5.7),
        preset("EMO Starlight Keys", C,
               [osc("Sine", 0, shape=0.1, level=0.45), osc("Sine", 12, shape=0.05, level=0.2), osc("Sine", 24, level=0.04), osc("Triangle", 0, level=0.15)],
               cutoff=3000, reso=0.0, amp=(0.006, 1.8, 0.35, 1.2), menv=(0.0, 0.12, 0.0, 0.1),
               mods=[("Env 3", "Osc 3 Level", 1.0), ("Env 3", "Osc 1 Shape", 0.25)],
               fx=dict(space, reverb=0.52, delay=0.3), gain_db=-4.3),
        preset("EMO Velvet EP Keys", C,
               [osc("Sine", 0, shape=0.35, level=0.55), osc("Square", 0, 0.04, shape=0.2, level=0.08), osc("Sine", -12, level=0.1)],
               cutoff=1600, reso=0.05, envamt=0.1, amp=(0.005, 1.6, 0.4, 0.9), fenv=(0.0, 0.6, 0.3, 0.5),
               menv=(0.0, 0.2, 0.0, 0.15), mods=[("Env 3", "Osc 1 Shape", 0.3)], lfo1=dict(rate=3.5, amount=0.08, target="Volume"),
               uni=(2, 0.08, 0.7), fx=dict(space, chorus=0.45), gain_db=-3.8),

        # ======================= LEADS: loud like pain, beautiful, breath-taking =======================
        preset("EMO Pain Lead", C,
               [osc("Saw", 0, -0.06, level=0.42), osc("Saw", 0, 0.06, level=0.42), osc("Saw", 12, 0.03, level=0.14), osc("Sine", -12, level=0.12)],
               cutoff=2600, reso=0.1, envamt=0.12, amp=(0.015, 0.6, 0.9, 0.6), fenv=(0.0, 0.4, 0.7, 0.5),
               lfo1=dict(rate=5.2, amount=0.035, target="Pitch"), uni=(5, 0.12, 0.9), mono=True, glide_s=0.09,
               pitch_env=(-1.0, 0.07),     # scoops up into every note, like a voice
               fx=dict(reverb=0.42, reverbSize=0.8, delay=0.35, chorus=0.2, distortion=0.08, mix=0.5, lowCut=350), gain_db=1.5,
               mods=[("Macro 1", "Cutoff", 0.35), ("Velocity", "Cutoff", 0.15)]),
        preset("EMO Breathless Lead", C,
               [osc("Saw", 0, -0.04, level=0.45), osc("Square", 0, 0.05, shape=0.25, level=0.3), osc("Noise", 0, shape=0.7, level=0.03)],
               mode="Formant", cutoff=900, reso=0.4, envamt=0.12, amp=(0.02, 0.6, 0.9, 0.6), fenv=(0.04, 0.5, 0.6, 0.4),
               lfo1=dict(rate=5.0, amount=0.03, target="Pitch"), uni=(3, 0.1, 0.8), mono=True, glide_s=0.1,
               pitch_env=(-0.8, 0.08), fx=dict(reverb=0.45, reverbSize=0.82, delay=0.35, chorus=0.2, mix=0.5, lowCut=350), gain_db=-0.4),
        preset("EMO Crying Lead", C,
               [osc("Sine", 0, shape=0.25, level=0.55), osc("Saw", 0, 0.04, level=0.25), osc("Sine", 12, level=0.1)],
               cutoff=2600, reso=0.08, amp=(0.02, 0.6, 0.9, 0.7), lfo1=dict(rate=5.5, amount=0.045, target="Pitch"),
               mono=True, glide_s=0.12, pitch_env=(-1.5, 0.1),
               fx=dict(reverb=0.45, reverbSize=0.82, delay=0.4, chorus=0.15, mix=0.5, lowCut=350), gain_db=-2.4),
        preset("EMO Heaven Lead", C,
               [osc("Saw", 0, level=0.35), osc("Saw", 12, 0.05, level=0.25), osc("Sine", 19, level=0.06), osc("Sine", 0, level=0.2)],
               cutoff=4000, reso=0.05, envamt=0.1, amp=(0.02, 0.6, 0.9, 0.8), fenv=(0.0, 0.5, 0.7, 0.5),
               lfo1=dict(rate=5.0, amount=0.03, target="Pitch"), uni=(5, 0.14, 1.0), mono=True, glide_s=0.08,
               fx=dict(reverb=0.5, reverbSize=0.88, delay=0.38, chorus=0.25, mix=0.5, lowCut=400), gain_db=0.4),
        preset("EMO Scream Of Love Lead", C,
               [osc("Supersaw", 0, shape=0.3, level=0.45), osc("Square", 12, shape=0.2, level=0.12), osc("Sine", -12, level=0.15)],
               cutoff=2800, reso=0.15, drive=0.3, envamt=0.15, amp=(0.01, 0.6, 0.9, 0.6), fenv=(0.0, 0.3, 0.7, 0.4),
               lfo1=dict(rate=5.3, amount=0.035, target="Pitch"), mono=True, glide_s=0.07, pitch_env=(-1.0, 0.06),
               fx=dict(reverb=0.4, reverbSize=0.78, delay=0.32, chorus=0.15, distortion=0.18, mix=0.5, lowCut=350), gain_db=-2.1,
               mods=[("Macro 1", "Cutoff", 0.35), ("Macro 2", "Drive", 0.4)]),

        # ======================= BASS: ringing, bright, with vibration =======================
        preset("EMO Ringing Vibe Bass", C,
               [osc("Sine", 0, level=0.75), osc("Square", 0, shape=0.3, level=0.4), osc("Saw", 12, 0.04, level=0.1)],
               mode="Ladder", cutoff=750, reso=0.55, drive=0.25, envamt=0.3, amp=(0.001, 0.5, 0.8, 0.15), fenv=(0.0, 0.25, 0.3, 0.15),
               lfo1=dict(rate=1.0, amount=0.4, target="Volume", shape="Saw", sync="1/4"), lfo2=dict(rate=1.0, shape="Sine", sync="1/16"),
               mods=[("LFO 2", "Osc 2 Level", 0.55), ("LFO 2", "Cutoff", 0.08), ("Macro 1", "Cutoff", 0.35)],
               uni=(3, 0.1, 0.9), mono=True, glide_s=0.04, fx=dict(distortion=0.1, chorus=0.1, monoBass=120), gain_db=7.9),
        preset("EMO Glass Bell Bass", C,
               [osc("Sine", 0, shape=0.0, level=0.75), osc("Sine", 12, shape=0.0, level=0.25), osc("Sine", 19, level=0.06)],
               filter_on=False, amp=(0.001, 0.8, 0.7, 0.2), menv=(0.0, 0.15, 0.15, 0.1),
               lfo2=dict(rate=5.5, shape="Sine"), mods=[("Env 3", "Osc 1 Shape", 0.5), ("LFO 2", "Pitch", 0.01), ("LFO 2", "Osc 2 Level", 0.4)],
               mono=True, glide_s=0.05, fx=dict(reverb=0.15, reverbSize=0.5, mix=0.4, lowCut=400, monoBass=120), gain_db=4.0),
        preset("EMO Shimmer Pluck Bass", C,
               [osc("Saw", 0, -0.05, level=0.4), osc("Saw", 0, 0.05, level=0.35), osc("Sine", 0, level=0.7)],
               cutoff=1500, reso=0.3, envamt=0.35, amp=(0.001, 0.35, 0.45, 0.12), fenv=(0.0, 0.2, 0.2, 0.1),
               lfo2=dict(rate=1.0, shape="Triangle", sync="1/8T"), mods=[("LFO 2", "Cutoff", 0.15)],
               lfo1=dict(rate=1.0, amount=0.4, target="Volume", shape="Saw", sync="1/4"),
               uni=(4, 0.12, 1.0), mono=True, fx=dict(chorus=0.15, monoBass=120), gain_db=8.0),
        preset("EMO Heart Pulse Bass", C,
               [osc("Triangle", 0, level=0.55), osc("Sine", 0, level=0.6), osc("Square", 12, shape=0.4, level=0.12)],
               cutoff=1200, reso=0.25, envamt=0.25, amp=(0.001, 0.6, 0.8, 0.15), fenv=(0.0, 0.3, 0.3, 0.15),
               lfo2=dict(rate=1.0, shape="Sine", sync="1/16T"), mods=[("LFO 2", "Volume", 0.22), ("LFO 2", "Osc 3 Level", 0.6)],
               lfo1=dict(rate=1.0, amount=0.35, target="Volume", shape="Saw", sync="1/4"),
               uni=(3, 0.1, 0.9), mono=True, glide_s=0.03, fx=dict(chorus=0.15, monoBass=120), gain_db=4.4),
    ]

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    for name, fn in (("deep_house", deep_house), ("emotional", emotional)):
        bank = {"plugin": "RATO", "bank": name, "presets": fn()}
        with open(os.path.join(here, name + ".json"), "w") as fp:
            json.dump(bank, fp, indent=1)
        print(name, len(bank["presets"]))
