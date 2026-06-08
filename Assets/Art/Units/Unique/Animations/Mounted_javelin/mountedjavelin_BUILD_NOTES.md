# Mounted Javelin Thrower — build notes

Generated art set: **Persian Immortal (mounted) base** + **Mali Skirmisher above-pelvis (javelin-throwing) motion** grafted onto the rider.

## What was combined (final)
Two tiers, split by passive vs combat:

- **Passive clips** (Idle, Run, Fidget, Heal, Die*, XFade*, RunDie*) — **Immortal seated body**, only
  the **right arm** grafted from the skirmisher (`Bip01 R Clavicle/UpperArm/ForeArm/Hand`). The rider
  sits naturally (reins), because the skirmisher's standing torso tips a seated rider backward.
- **Combat clips** (StrikeA/B, FortifyA/B, FortifyA_Idle/B_Idle, HurtA/B, RangedFortify, RangedStrike,
  Ranged_Idle) — **full skirmisher upper body** (`Spine, Spine1, Neck, Head` + both arms), because the
  throw/stab use the whole torso. The malformed left shoulder is fixed by folding the skirmisher's
  clavicle into the `L UpperArm` retarget; the lower body is the Immortal **idle** (steady) with a
  **−50° horse yaw** so the angled combat torso reads as facing the enemy (uniform across all combat).
  Weapon/prop nodes (`MaliSkirmisher_Weapon01/02/_Toss01`, `_Shield`, `horn01/02`) are carried
  verbatim. Fortify transitions are seated→stance two-pose blends (start sampled from idle, no pop);
  strikes/holds/hurts carry the skirmisher's full motion with the left arm baked per-frame.

Built by `scripts/kf_retarget.py` (`build_two_pose`, `build_ranged_full`, `rotate_horse_yaw`).

The skeletons use different bone names (`BIP …` vs `Bip01 …`, and `Forearm` vs `ForeArm`); the
splice keeps each Immortal controlled-block shell (correct `Bip01` target) and only swaps in the
Skirmisher's interpolator, so no targets had to be renamed. Both source spline-data sets coexist in
each merged `.kf`. Only the human upper-body **bones** were taken — the Skirmisher's weapon/shield/
horn/quiver nodes were intentionally dropped (they don't exist on the Immortal skeleton).

## Files
- `mountedjavelin.kfm` — Immortal KFM, strings renamed `PersianImmortal`→`MountedJavelin`. Covers
  the 20 standard states. Lengths/IDs/transition graph preserved exactly.
- `mountedjavelin.nif`, `_fx.nif`, `_freeze1000/1021/2021.nif` — byte-identical copies of the
  Immortal meshes (renamed). Textures kept under their original names (`persian_immortal_128.dds`,
  `persian_immortal_horse_128.dds`) because the NIFs reference them by bare filename.
- `mountedjavelin_md_*.kf` — 23 animation clips (see timing table).

## Timing decisions (donor retimed so start+end match the target clip)
**Common clips — container = Immortal, donor upper body retimed to the Immortal duration:**

| Clip | Immortal s | Skirmisher s | Donor upper body |
|---|---|---|---|
| Idle | 3.0 | 4.0 | sped up ×0.750 |
| Fidget | 3.0 | 5.333 | sped up ×0.563 |
| Run | 0.533 | 0.6 | sped up ×0.889 |
| FortifyA_Idle | 2.333 | 3.0 | sped up ×0.778 |
| XFadeIn/Out, Heal, FortifyA/B, FortifyB_Idle, StrikeA/B, HurtA/B, DieA/B, DieA/B_Fade | (equal) | (equal) | no retime |

(XFadeIn/XFadeOut contain no upper-body channels in either source, so they are effectively the
Immortal transition clips, renamed.)

**Ranged clips (new) — donor defines duration, Immortal lower body borrowed + retimed:**

| New clip | Donor s | Lower body from | Lower body retime |
|---|---|---|---|
| RangedStrike | 0.7 | Immortal **Idle** (3.0) | slowed ×0.233 |
| RangedFortify | 0.5 | Immortal FortifyA (0.6) | slowed ×0.833 |
| Ranged_Idle | 4.0 | Immortal Idle (3.0) | slowed ×1.333 |

RangedStrike uses the Immortal **idle** lower body (not StrikeA) so the horse stays still and faces
the target while the rider throws — the Immortal melee strikes turn the horse (StrikeB yaws it ~26°),
which read as "facing the enemy at a wrong angle" for a stationary thrower. The melee `StrikeA/B`
clips keep that lunge-turn (in case the unit also fights in melee).

**RunDie / RunDie_Fade**: no Skirmisher counterpart → kept as pure Immortal (mounted fall).

### RangedFortify — full-upper-body two-pose blend (rebuilt)
A single throwing arm wasn't enough — the throw uses the whole upper body. So RangedFortify is now
authored as a "raise into the ready stance" transition: every upper-body bone (`Spine, Spine1, Neck,
Head` + both arms) interpolates from the rider's **seated pose at frame 0** to the **skirmisher's
ranged-fortify aim pose at the final frame**. This keeps the rest posture seated (the lean only
appears as the wind-up) and is entered deliberately, so it doesn't pollute idle.
- Right arm / spine / neck use the skirmisher's aim pose directly (their binds match the Immortal).
- The **left arm is retargeted** (`I_bind · (S_clav·S_ua)_bind⁻¹ · (S_clav·S_ua)_pose`) — the
  skirmisher's missing-on-the-Immortal left clavicle is *folded into* the `L UpperArm`, correcting
  the malformed left-shoulder bind without adding a rig node.
- Only rotations are retargeted; translations stay at the Immortal bind (no stretching).
- Legs/horse are the Immortal `fortifya` lower body (seated) — **adjust separately**. Weapon nodes
  preserved. Built by `scripts/kf_retarget.py build-rangedfortify`.
- START is sampled from the deployed idle so the transition out of idle doesn't pop.

### RangedStrike / Ranged_Idle — full-motion (rebuilt)
Built by `scripts/kf_retarget.py build-rangedstrike` / `build-ranged_idle`. Unlike RangedFortify's
two-pose blend, these carry the skirmisher's **full motion** (throw / aim-sway) on the whole upper
body. Direct bones (spine, neck, head, right arm, left forearm/hand) are grafted from the skirmisher
clip; the **left upper arm is baked per-frame** with the folded clavicle+upperarm retarget (22 keys
for the throw, 123 for the aim loop). Lower body = Immortal idle (horse faces the target); weapon
nodes preserved. Fortify-end → strike-start continuity verified (~4.4 deg on direct bones, 0 deg on
the retargeted left arm), so the wind-up flows into the release without a pop.

### Horse yaw offset for ranged facing
The skirmisher's throwing torso is angled, so the horse is yawed **−50°** (`scripts/kf_retarget.py
rotate-horse <clip> -50`) in the ranged clips so the rider's upper body reads as facing the enemy
(vs the Immortal melee's +30° turn). The aim/throw clips (idle lower body, base −90°) land at
HorseBip yaw **−140°** = forward. The hurt clips' Immortal-hurt lower body already turns the horse
~26°, so they land at −113.8° (~26° short of forward) — revisit if the hurt should face forward too
(rebase the hurts on the idle lower body, or use a larger offset).

**HurtA / HurtB are the ranged hurts.** The skirmisher is a javelin thrower, so its HurtA/HurtB are
already ranged-context reactions. They're rebuilt the same full-motion way (`build_ranged_full` with
the Immortal hurt clip as lower body so the horse flinches) — full upper body, left upper arm baked
per-frame (22 keys), weapon nodes preserved — rather than the earlier right-arm-only version.

## Why only the right arm (the rejected wider grafts)
Three things made a wider graft fail on the seated rider, all traced and discarded in order:

1. **Left arm — malformed bind.** The Immortal rig has `Bip01 R Clavicle` but **no left clavicle**,
   and its `Bip01 L UpperArm` bind frame is rotated ~90°+ vs the right arm and vs the skirmisher
   (right arm + both forearms are fine). Since `.kf` transforms are absolute-local with baked
   translations, the skirmisher's left-arm rotations land in the wrong frame → dislocated arm.
   Inserting a clavicle node didn't help (the upper-arm bone's *own* frame is wrong) and was reverted.
2. **Spine — wrong rest posture.** The skirmisher's standing spine tipped the seated rider backward
   (idle), leaned him sideways when fortified, and — because the body mesh is skin-weighted across the
   spine↔pelvis boundary — dragged the hip/thigh mesh through the horse (the leg *bones*, kept from the
   Immortal, never move; the mesh around them does).
3. **Strike — horse turn.** The Immortal melee strikes yaw the horse (StrikeB ~26°) for a lunge; on a
   stationary thrower that looks like facing the enemy wrong.

Resolution: keep the **entire Immortal seated body** (horse, legs, pelvis, spine/neck/head, left arm,
reins) and graft **only the right (throwing) arm** (`R Clavicle/UpperArm/ForeArm/Hand`). The throw
clip is rebased on the idle lower body so the horse faces the target. Posture, reins, legs and facing
all stay correct; the rider throws with the right arm. `mountedjavelin.nif`/`_fx.nif` are
byte-identical to the stock Immortal meshes.

If the skirmisher's torso/left-arm motion is ever wanted, it needs a proper retarget
(`I_bind · S_bind⁻¹ · S(t)`) — see [[kf-animation-splice-pyffi]].

## Known limitations / follow-ups
1. **Ranged clips are not yet in the KFM.** `mountedjavelin_md_ranged*.kf` exist on disk but the
   safe KFM rename only carries the Immortal's 20 standard states. Wiring `RangedStrike` /
   `RangedFortify` / `Ranged_Idle` into the KFM transition graph (and giving the unit ranged
   behaviour in UnitInfo) is a separate integration step.
2. **Weapon/projectile nodes: animation done, model nodes still needed.** Every clip that has a
   skirmisher source (all 19 — idle/run/fidget/heal/fortify*/strike*/hurt*/die*/ranged*) now drives
   the Skirmisher's weapon/prop nodes verbatim, under their original names:
   `MaliSkirmisher_Weapon01`, `_Weapon02`, `_Weapon_Toss01`, `_Shield`, `horn01`, `horn02` — each
   with its `NiVisController` show/hide toggle plus transform channel (held javelins positioned
   throughout; in `RangedStrike` the held one hides and `_Weapon_Toss01` flies). The two exceptions
   are `RunDie`/`RunDie_Fade` (Immortal-only, no skirmisher source) and `XFadeIn`/`XFadeOut` (the
   skirmisher's own transitions drive no weapon nodes).
   These channels are inert until the matching nodes exist in the model: add nodes with exactly
   these names to `mountedjavelin.nif`/`_fx.nif`. The Immortal's `Spear` channel is still present
   too; remove it from the mesh if the unit should carry javelins instead.
3. **Not yet validated in-engine.** All files round-trip cleanly through the NIF reader, but the
   merged motion (especially retimed/seated upper body) should be eyeballed in-game; tune
   retime factors or lower-body source per clip if anything reads oddly.

Validation: 23/23 `.kf` and 5/5 `.nif` re-read without error; merged clips confirmed to carry the
12 donor upper-body bones + 27 horse blocks + correct timing window.
