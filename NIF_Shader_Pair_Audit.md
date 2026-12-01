# Plain vs shader NIF audit

Every art define in `CIV4ArtDefines_Unit.xml` whose `<NIF>` and `<SHADERNIF>` differ: 738 distinct pairs, covering 766 art defines. Vanilla files were read straight from the Civ4 FPKs.

Ignored as expected shader-only differences: skin partition, extra gloss/glow/environment maps, TeamColor.bmp slot layout, node names and bone rest transforms. Meshes are matched by geometry (bounds + vertex count), not by name, and compared in rest-pose world space. A mesh that is hidden by default and has no partner is ignored (helper/bone meshes, animation-toggled props).

Limits: textures are checked for existence, not content; skin weights and animation compatibility are not compared (only the set of bones a mesh is skinned to).

| Category | Pairs | Meaning |
|---|---|---|
| BROKEN | 22 | plain NIF would render wrong: unreadable, missing textures, a visible mesh of the fx absent, or a skinned mesh left rigid under the root |
| MODEL-DIFF | 74 | model itself differs: geometry, extra meshes, UV mapping, diffuse texture or skin bones |
| SHADER-BROKEN | 0 | shader NIF unreadable (plain not compared) |
| MINOR | 34 | same meshes and bounds; vertex count/order, default visibility, or rigid-vs-skinned attachment differs |
| IDENTICAL | 608 | only shader-only differences |

Finding types across all pairs: MODEL geometry 84, MINOR vert-count 73, BROKEN mesh-missing 34, MODEL texture 29, MODEL uv 27, MODEL mesh-extra 24, MINOR vert-order 20, MODEL skin-bones 5

## BROKEN (22)

### `Art/Units/Unique/Artstyle_African/WU_Great_Bombard_Africa/OttomanBombardEarly.nif`

- shader: `Art/Units/Unique/Artstyle_African/WU_Great_Bombard_Africa/OttomanBombardEarly_fx.nif`
- units: GREAT_BOMBARD (AFRICAN style)
- art defines: GREAT_BOMBARD_AFRO_EARLY
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#0..012" (620 verts, bounds [-74.4, 36.9, 0.2, 3.5, 60.0, 85.4])
- MODEL geometry: Warrior_Body.017: same vertex count, max deviation 32.00 (33% of size)
- MODEL mesh-extra: plain has extra mesh "Editable Poly@#0..012" (620 verts, bounds [-106.0, 38.6, 0.2, -26.6, 62.1, 87.1])

### `Art/Units/Unique/Artstyle_Europe/WU_Great_Bombard_Euro/OttomanBombardEarly.nif`

- shader: `Art/Units/Unique/Artstyle_Europe/WU_Great_Bombard_Euro/OttomanBombardEarly_fx.nif`
- units: GREAT_BOMBARD (EUROPEAN style), GREAT_BOMBARD (SOUTH_AMERICA style)
- art defines: GREAT_BOMBARD_EURO_EARLY
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#0" (469 verts, bounds [-74.6, 37.7, -1.0, 4.0, 55.5, 83.8])
- MODEL geometry: Warrior_Body.017: same vertex count, max deviation 32.00 (33% of size)
- MODEL mesh-extra: plain has extra mesh "Editable Poly@#0" (469 verts, bounds [-106.2, 39.3, -1.0, -26.0, 57.5, 85.5])

### `Art/Units/Unique/Celt/Celtic_Barbarian/Celtic_Warrior.nif`

- shader: `Art/Units/Unique/Celt/Celtic_Barbarian/Celtic_Warrior_FX.nif`
- units: CELTIC_GALLIC_WARRIOR
- art defines: CELTIC_GALLIC_WARRIOR
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#2" (19 verts, bounds [40.6, -12.2, 20.4, 60.4, -3.3, 112.4])
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#2" (19 verts, bounds [30.7, -16.8, 20.3, 64.0, 3.3, 107.0])
- BROKEN mesh-missing: plain lacks mesh "mesh-2" (116 verts, bounds [24.9, -14.3, 37.8, 65.9, 8.3, 109.0])
- MODEL uv: Celtic_Warrior_Body: UV mapping differs (max 0.03)
- MODEL geometry: Celtic_Warrior_Axe ~ mesh-2: 36 vs 145 verts, 38 vs 194 tris, bounds [-79.1, -22.2, 57.0, -42.7, -2.7, 113.9] vs [-72.2, -21.1, 57.9, -43.0, -4.5, 128.6]
- MODEL texture: Celtic_Warrior_Axe ~ mesh-2: plain uses celticwarrior_128.dds, fx uses celtic_weapons_01_diffuse.dds, celtic_weapons_01_gloss.dds

### `Art/Units/Unique/Celt/Celtic_Barbarian/Celtic_Warrior.nif`

- shader: `Art/Units/Unique/Celt/Celtic_Barbarian/Celtic_Warrior_FX1.nif`
- units: CELTIC_GALLIC_WARRIOR
- art defines: CELTIC_GALLIC_WARRIOR_V1
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#2" (19 verts, bounds [40.6, -12.2, 20.4, 60.4, -3.3, 112.4])
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#2" (19 verts, bounds [30.7, -16.8, 20.3, 64.0, 3.3, 107.0])
- BROKEN mesh-missing: plain lacks mesh "mesh-2" (116 verts, bounds [24.9, -14.3, 37.8, 65.9, 8.3, 109.0])
- MODEL uv: Celtic_Warrior_Body: UV mapping differs (max 0.03)
- MODEL texture: Celtic_Warrior_Body: plain uses celticwarrior_128.dds, fx uses celticwarrior_1281.dds, celticwarrior_128_gloss.dds
- MODEL geometry: Celtic_Warrior_Axe ~ mesh-2: 36 vs 145 verts, 38 vs 194 tris, bounds [-79.1, -22.2, 57.0, -42.7, -2.7, 113.9] vs [-72.2, -21.1, 57.9, -43.0, -4.5, 128.6]
- MODEL texture: Celtic_Warrior_Axe ~ mesh-2: plain uses celticwarrior_128.dds, fx uses celtic_weapons_01_diffuse.dds, celtic_weapons_01_gloss.dds

### `Art/Units/Unique/Celt/Celtic_Barbarian/Celtic_Warrior.nif`

- shader: `Art/Units/Unique/Celt/Celtic_Barbarian/Celtic_Warrior_FX2.nif`
- units: CELTIC_GALLIC_WARRIOR
- art defines: CELTIC_GALLIC_WARRIOR_V2
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#2" (19 verts, bounds [40.6, -12.2, 20.4, 60.4, -3.3, 112.4])
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#2" (19 verts, bounds [30.7, -16.8, 20.3, 64.0, 3.3, 107.0])
- BROKEN mesh-missing: plain lacks mesh "mesh-2" (116 verts, bounds [24.9, -14.3, 37.8, 65.9, 8.3, 109.0])
- MODEL uv: Celtic_Warrior_Body: UV mapping differs (max 0.03)
- MODEL texture: Celtic_Warrior_Body: plain uses celticwarrior_128.dds, fx uses celticwarrior_1282.dds, celticwarrior_128_gloss.dds
- MODEL geometry: Celtic_Warrior_Axe ~ mesh-2: 36 vs 145 verts, 38 vs 194 tris, bounds [-79.1, -22.2, 57.0, -42.7, -2.7, 113.9] vs [-72.2, -21.1, 57.9, -43.0, -4.5, 128.6]
- MODEL texture: Celtic_Warrior_Axe ~ mesh-2: plain uses celticwarrior_128.dds, fx uses celtic_weapons_01_diffuse.dds, celtic_weapons_01_gloss.dds

### `Art/Units/Unique/Egypt/F16_Multirole/Jet_Fighter.nif`

- shader: `Art/Units/Unique/Egypt/F16_Multirole/Jet_Fighter_FX.nif`
- units: MULTIROLE_COMBAT_AICRAFT_EGYPT
- art defines: MULTIROLE_COMBAT_AICRAFT_EGYPT
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#1:1" (4 verts, bounds [43.4, 34.5, -1.3, 44.7, 34.6, -0.1])
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 1.00 (1% of size)
- MODEL mesh-extra: plain has extra mesh "Editable Poly@#1:1" (37 verts, bounds [-43.3, 10.7, -0.6, 43.4, 67.8, 30.2])
- MINOR vert-count: Editable Mesh: 807 vs 781 verts, same bounds and ~same triangles (764 vs 740)
- MINOR vert-count: Editable Poly@#1:0: 1021 vs 1058 verts, same bounds and ~same triangles (915 vs 934)

### `Art/Units/Unique/French/NS_SotL_France/Ship_of_the_Line.nif`

- shader: `Art/Units/Unique/French/NS_SotL_France/Ship_of_the_Line_FX.nif`
- units: LINE_FRANCE
- art defines: LINE_FRANCE
- BROKEN mesh-missing: plain lacks mesh "Box01" (18 verts, bounds [-11.3, -293.6, 322.3, 15.6, -132.8, 356.7])
- MINOR vert-count: Ship_of_the_Line_Hull:0: 1393 vs 1392 verts, same bounds and ~same triangles (1195 vs 1195)

### `Art/Units/Unique/Greece/F16_Multirole/Jet_Fighter.nif`

- shader: `Art/Units/Unique/Greece/F16_Multirole/Jet_Fighter_FX.nif`
- units: MULTIROLE_COMBAT_AICRAFT_GREECE
- art defines: MULTIROLE_COMBAT_AICRAFT_GREECE
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#1:1" (4 verts, bounds [43.4, 34.5, -1.3, 44.7, 34.6, -0.1])
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 1.00 (1% of size)
- MODEL mesh-extra: plain has extra mesh "Editable Poly@#1:1" (37 verts, bounds [-43.3, 10.7, -0.6, 43.4, 67.8, 30.2])
- MINOR vert-count: Editable Mesh: 807 vs 781 verts, same bounds and ~same triangles (764 vs 740)
- MINOR vert-count: Editable Poly@#1:0: 1021 vs 1058 verts, same bounds and ~same triangles (915 vs 934)

### `Art/Units/Unique/Hungary/hungarian_settler/hungarian_male_settler/mongol_settler_b.nif`

- shader: `Art/Units/Unique/Hungary/hungarian_settler/hungarian_male_settler/mongol_settler_b_fx.nif`
- units: SETTLER_HUNGARY
- art defines: SETTLER_MALE_HUNGARY
- BROKEN mesh-missing: plain lacks mesh "Editable Mesh" (560 verts, bounds [-57.2, -16.8, -0.0, 57.2, 20.4, 120.5])
- MODEL mesh-extra: plain has extra mesh "Editable Mesh" (560 verts, bounds [-18.3, 0.4, -57.2, 18.8, 120.9, 57.2])

### `Art/Units/Unique/Israel/F16_Multirole/Jet_Fighter.nif`

- shader: `Art/Units/Unique/Israel/F16_Multirole/Jet_Fighter_FX.nif`
- units: MULTIROLE_COMBAT_AICRAFT_ISRAEL
- art defines: MULTIROLE_COMBAT_AICRAFT_ISRAEL
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#1:1" (4 verts, bounds [43.4, 34.5, -1.3, 44.7, 34.6, -0.1])
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 1.00 (1% of size)
- MODEL mesh-extra: plain has extra mesh "Editable Poly@#1:1" (37 verts, bounds [-43.3, 10.7, -0.6, 43.4, 67.8, 30.2])
- MINOR vert-count: Editable Mesh: 807 vs 781 verts, same bounds and ~same triangles (764 vs 740)
- MINOR vert-count: Editable Poly@#1:0: 1021 vs 1058 verts, same bounds and ~same triangles (915 vs 934)

### `Art/Units/Unique/Japan/improved_horse_archer_japan/yabusame.nif`

- shader: `Art/Units/Unique/Japan/improved_horse_archer_japan/yabusame_fx.nif`
- units: IMPROVED_HORSE_ARCHER_JAPAN
- art defines: IMPROVED_HORSE_ARCHER_JAPAN
- BROKEN mesh-missing: plain lacks mesh "cool_hat" (78 verts, bounds [-5.5, -6.4, 123.7, 5.6, 6.2, 148.4])
- MODEL uv: HorseArcher_bow: UV mapping differs (max 0.74)
- MODEL geometry: HorseArcher_Horse: same vertex count, max deviation 4.02 (3% of size)
- MINOR vert-order: PolyMesh: same vertices, reordered
- MINOR vert-order: Editable Poly: same vertices, reordered
- MINOR vert-order: poleflag_short: same vertices, reordered
- MINOR vert-order: PolyMesh: same vertices, reordered
- MINOR vert-order: PolyMesh: same vertices, reordered
- MINOR vert-order: PolyMesh: same vertices, reordered
- MINOR vert-order: Editable Poly@#0: same vertices, reordered
- MINOR vert-order: Editable Poly@#0: same vertices, reordered
- MINOR vert-order: HorseArcher_Rider: same vertices, reordered
- MINOR vert-order: HorseArcher_bow: same vertices, reordered

### `Art/Units/Unique/Japan/Warlord_Modern/Warlord_Modern.nif`

- shader: `Art/Units/Unique/Japan/Warlord_Modern/Warlord_Modern_FX.nif`
- units: GREAT_GENERAL_JAPAN
- art defines: WARLORD_MODERN_JAPAN
- BROKEN mesh-missing: plain lacks mesh "GermanHead" (127 verts, bounds [-7.5, -9.9, 102.6, 7.7, 8.5, 125.4])
- MODEL geometry: Editable Mesh@#0: 96 vs 95 verts, 50 vs 66 tris, bounds [-71.1, -16.2, 64.0, -51.5, 3.0, 81.7] vs [-67.4, -13.5, 62.6, -50.5, 3.0, 82.0]
- MODEL geometry: Editable Mesh: 42 vs 88 verts, 21 vs 57 tris, bounds [51.5, -58.3, 76.3, 56.9, -0.4, 78.6] vs [51.0, -57.1, 75.8, 56.8, 13.4, 86.4]
- MINOR vert-count: Modern_Warlord_body: 575 vs 576 verts, same bounds and ~same triangles (620 vs 620)

### `Art/Units/Unique/Korea/F16_Multirole/Jet_Fighter.nif`

- shader: `Art/Units/Unique/Korea/F16_Multirole/Jet_Fighter_FX.nif`
- units: MULTIROLE_COMBAT_AICRAFT_KOREA
- art defines: MULTIROLE_COMBAT_AICRAFT_KOREA
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#1:1" (4 verts, bounds [43.4, 34.5, -1.3, 44.7, 34.6, -0.1])
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 1.00 (1% of size)
- MODEL mesh-extra: plain has extra mesh "Editable Poly@#1:1" (37 verts, bounds [-43.3, 10.7, -0.6, 43.4, 67.8, 30.2])
- MINOR vert-count: Editable Mesh: 807 vs 781 verts, same bounds and ~same triangles (764 vs 740)
- MINOR vert-count: Editable Poly@#1:0: 1021 vs 1058 verts, same bounds and ~same triangles (915 vs 934)

### `Art/Units/Unique/Ottoman/f16_Turkey/Jet_Fighter.nif`

- shader: `Art/Units/Unique/Ottoman/f16_Turkey/Jet_Fighter_FX.nif`
- units: MULTIROLE_COMBAT_AICRAFT_OTTOMAN
- art defines: MULTIROLE_COMBAT_AICRAFT_OTTOMAN
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#1:1" (4 verts, bounds [43.4, 34.5, -1.3, 44.7, 34.6, -0.1])
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 1.00 (1% of size)
- MODEL mesh-extra: plain has extra mesh "Editable Poly@#1:1" (37 verts, bounds [-43.3, 10.7, -0.6, 43.4, 67.8, 30.2])
- MINOR vert-count: Editable Mesh: 807 vs 781 verts, same bounds and ~same triangles (764 vs 740)
- MINOR vert-count: Editable Poly@#1:0: 1021 vs 1058 verts, same bounds and ~same triangles (915 vs 934)

### `Art/Units/Unique/Poland/F16/Jet_Fighter.nif`

- shader: `Art/Units/Unique/Poland/F16/Jet_Fighter_FX.nif`
- units: MULTIROLE_COMBAT_AICRAFT_POLAND
- art defines: MULTIROLE_COMBAT_AICRAFT_POLAND
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#1:1" (4 verts, bounds [43.4, 34.5, -1.3, 44.7, 34.6, -0.1])
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 1.00 (1% of size)
- MODEL mesh-extra: plain has extra mesh "Editable Poly@#1:1" (37 verts, bounds [-43.3, 10.7, -0.6, 43.4, 67.8, 30.2])
- MINOR vert-count: Editable Mesh: 807 vs 781 verts, same bounds and ~same triangles (764 vs 740)
- MINOR vert-count: Editable Poly@#1:0: 1021 vs 1058 verts, same bounds and ~same triangles (915 vs 934)

### `Art/Units/Unique/Russia/NS_SotL_Russia/Ship_of_the_Line.nif`

- shader: `Art/Units/Unique/Russia/NS_SotL_Russia/Ship_of_the_Line_FX.nif`
- units: LINE_RUSSIA
- art defines: LINE_RUSSIA
- BROKEN mesh-missing: plain lacks mesh "Box01" (18 verts, bounds [-11.3, -293.6, 322.3, 15.6, -132.8, 356.7])
- MINOR vert-count: Ship_of_the_Line_Hull:0: 1393 vs 1357 verts, same bounds and ~same triangles (1195 vs 1192)

### `Art/Units/Unique/Shared/AF_Multirole_F16/Jet_Fighter.nif`

- shader: `Art/Units/Unique/Shared/AF_Multirole_F16/Jet_Fighter_FX.nif`
- units: MULTIROLE_COMBAT_AICRAFT_F16
- art defines: MULTIROLE_COMBAT_AICRAFT_F16
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#1:1" (4 verts, bounds [43.4, 34.5, -1.3, 44.7, 34.6, -0.1])
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 1.00 (1% of size)
- MODEL mesh-extra: plain has extra mesh "Editable Poly@#1:1" (37 verts, bounds [-43.3, 10.7, -0.6, 43.4, 67.8, 30.2])
- MINOR vert-count: Editable Mesh: 807 vs 781 verts, same bounds and ~same triangles (764 vs 740)
- MINOR vert-count: Editable Poly@#1:0: 1021 vs 1058 verts, same bounds and ~same triangles (915 vs 934)

### `Art/Units/Unique/Shared/LN_Dog_Travois/Wolf.nif`

- shader: `Art/Units/Unique/Shared/LN_Dog_Travois/Wolf_FX.nif`
- units: NATIVE_AMERICAN_SETTLER, SETTLER_MAYA
- art defines: DOG_TRAVOIS
- BROKEN mesh-missing: plain lacks mesh "iroquois_travois_M3Shape_1" (8 verts, bounds [-12.3, 30.2, 15.1, 11.8, 37.0, 29.8])
- MODEL geometry: iroquois_travois_M1Shape_0: same vertex count, max deviation 22.63 (16% of size)
- MODEL mesh-extra: plain has extra mesh "iroquois_travois_M3Shape_1" (8 verts, bounds [-12.4, 48.6, 11.6, 11.8, 54.9, 26.1])

### `Art/Units/Unique/Zulu/zulu_maceman/Basotho_Warrior.nif`

- shader: `Art/Units/Unique/Zulu/zulu_maceman/Basotho_Warrior_Gloss_FX.nif`
- units: MACEMAN_ZULU
- art defines: MACEMAN_ZULU
- BROKEN mesh-missing: plain lacks mesh "Tri SumerianVulture_Body 0" (56 verts, bounds [-19.2, -14.8, 81.8, 19.0, 7.5, 115.0])
- MODEL geometry: Leopard: 288 vs 232 verts, 352 vs 300 tris, bounds [-19.2, -14.8, 34.5, 19.0, 58.1, 115.0] vs [-18.6, -13.0, 34.5, 18.6, 58.1, 103.8]

### `Art/Units/WarElephant/WarElephant.nif`

- shader: `Art/Units/Unique/Aztec/Aztec_War_Elephant/warelephant_fx.nif`
- units: WAR_ELEPHANT_AZTEC
- art defines: WAR_ELEPHANT_AZTEC
- BROKEN mesh-missing: plain lacks mesh "Object01" (36 verts, bounds [-1.5, 9.2, 307.0, 10.6, 12.2, 320.9])
- BROKEN mesh-missing: plain lacks mesh "Editable Poly" (33 verts, bounds [-40.6, -60.3, 261.1, -28.0, -45.0, 275.7])
- BROKEN mesh-missing: plain lacks mesh "Editable Poly" (33 verts, bounds [28.8, -60.3, 261.1, 41.4, -45.0, 275.8])
- BROKEN mesh-missing: plain lacks mesh "torch02" (57 verts, bounds [25.1, 46.9, 256.3, 34.4, 55.0, 323.1])
- BROKEN mesh-missing: plain lacks mesh "Scout_Man:1" (435 verts, bounds [-58.1, -16.7, 0.3, 58.3, 9.2, 123.9])
- MODEL geometry: WarElephant-Carriage:1 ~ Editable Poly@#0: 48 vs 633 verts, 24 vs 213 tris, bounds [-41.3, 23.5, 190.6, 35.8, 82.8, 365.2] vs [-56.2, 2.4, 201.7, 23.0, 79.0, 355.6]
- MODEL texture: WarElephant-Carriage:1 ~ Editable Poly@#0: plain uses warelephant_spear.dds, fx uses zulu_impi.dds
- MODEL mesh-extra: plain has extra mesh "WarElephant-Driver" (409 verts, bounds [112.5, -13.5, -0.4, 227.8, 10.6, 137.2])

### `Art/Units/WarElephant/WarElephant.nif`

- shader: `Art/Units/Unique/Artstyle_Orient/LC_Elephant_Orient/warelephant_fx.nif`
- units: WAR_ELEPHANT (ASIAN style)
- art defines: WAR_ELEPHANT_CHINA
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#1" (422 verts, bounds [-55.4, -15.8, 0.6, 56.2, 16.7, 124.4])
- MODEL geometry: WarElephant-Carriage:0 ~ Asian Carriage: 283 vs 802 verts, 221 vs 380 tris, bounds [-46.7, -87.2, 167.7, 49.4, 86.0, 291.2] vs [-48.8, -88.7, 169.0, 48.6, 84.1, 335.4]
- MODEL texture: WarElephant-Carriage:0 ~ Asian Carriage: plain uses warelephant_carriage_128.dds, fx uses asian_warelephant_256.dds
- MODEL mesh-extra: plain has extra mesh "WarElephant-Driver" (409 verts, bounds [112.5, -13.5, -0.4, 227.8, 10.6, 137.2])
- MODEL mesh-extra: plain has extra mesh "WarElephant-Carriage:1" (48 verts, bounds [-41.3, 23.5, 190.6, 35.8, 82.8, 365.2])
- MINOR vert-order: WarElephant ~ Editable Mesh: same vertices, reordered

### `Art/Units/WarElephant/WarElephant.nif`

- shader: `Art/Units/Unique/Japan/Japanese_War_Elephant/warelephant_fx.nif`
- units: WAR_ELEPHANT_JAPAN
- art defines: WAR_ELEPHANT_JAPAN
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#1" (74 verts, bounds [-5.7, -10.6, 287.8, 9.0, 5.8, 310.4])
- BROKEN mesh-missing: plain lacks mesh "Cone01" (49 verts, bounds [-18.0, -22.0, 303.8, 21.1, 17.1, 315.0])
- BROKEN mesh-missing: plain lacks mesh "Editable Poly@#1" (422 verts, bounds [-55.4, -15.7, 0.6, 56.2, 16.8, 124.4])
- MODEL geometry: WarElephant-Carriage:0 ~ Asian Carriage: 283 vs 802 verts, 221 vs 380 tris, bounds [-46.7, -87.2, 167.7, 49.4, 86.0, 291.2] vs [-48.8, -88.7, 169.0, 48.6, 84.1, 335.4]
- MODEL texture: WarElephant-Carriage:0 ~ Asian Carriage: plain uses warelephant_carriage_128.dds, fx uses asian_warelephant_256.dds
- MODEL mesh-extra: plain has extra mesh "WarElephant-Driver" (409 verts, bounds [112.5, -13.5, -0.4, 227.8, 10.6, 137.2])
- MODEL mesh-extra: plain has extra mesh "WarElephant-Carriage:1" (48 verts, bounds [-41.3, 23.5, 190.6, 35.8, 82.8, 365.2])
- MINOR vert-order: WarElephant ~ Editable Mesh: same vertices, reordered

## MODEL-DIFF (74)

### `Art/Units/Crossbowman/Crossbowman.nif`

- shader: `Art/Units/Crossbowman/Crossbowman_FX.nif`
- units: CROSSBOWMAN
- art defines: CROSSBOWMAN
- MODEL skin-bones: Editable Poly@#6 ~ Editable Poly@#7: skinned to 18 bones vs 16
- MINOR vert-count: Editable Mesh@#1 ~ Editable Mesh@#2: 85 vs 80 verts, same bounds and ~same triangles (64 vs 64)
- MINOR vert-count: Editable Mesh@#2 ~ Editable Mesh@#3: 85 vs 80 verts, same bounds and ~same triangles (64 vs 64)
- MINOR vert-count: Editable Mesh@#4 ~ Editable Mesh@#5: 85 vs 80 verts, same bounds and ~same triangles (64 vs 64)
- MINOR vert-count: Editable Mesh@#5 ~ Editable Mesh@#6: 85 vs 80 verts, same bounds and ~same triangles (64 vs 64)
- MINOR vert-count: PolyMesh ~ Editable Mesh: 29 vs 26 verts, same bounds and ~same triangles (15 vs 15)

### `Art/Units/Fighter/Fighter.nif`

- shader: `Art/Units/Unique/Armenia/fighter armenia/fighter_fx.nif`
- units: FIGHTER_ARMENIA
- art defines: FIGHTER_ARMENIA
- MODEL geometry: FighterDeathModel:0 ~ Fighter: 252 vs 429 verts, 262 vs 560 tris, bounds [-56.6, -23.0, -8.3, 55.9, 67.4, 14.6] vs [-51.0, -23.6, -10.2, 50.9, 68.9, 14.8]
- MODEL texture: FighterDeathModel:0 ~ Fighter: plain uses fighter_256.dds, fx uses lavochkin_lagg-3.dds
- MODEL mesh-extra: plain has extra mesh "Fighter_Body:0" (168 verts, bounds [-56.4, -23.0, -8.3, 56.6, 67.4, 14.6])
- MODEL mesh-extra: plain has extra mesh "Fighter_Body:1" (8 verts, bounds [0.6, 54.2, -8.7, 0.7, 64.6, -1.7])
- MODEL mesh-extra: plain has extra mesh "FighterDeathModel:1" (8 verts, bounds [0.4, 54.2, -8.7, 0.5, 64.6, -1.7])

### `Art/Units/Knight/Knight.nif`

- shader: `Art/Units/Knight/Knight_FX.nif`
- units: KNIGHT
- art defines: KNIGHT
- MODEL texture: Editable Mesh@#2: plain uses knight_horse_128.dds, fx uses knight-horse-gloss-128.dds, knight-horse128.dds
- MINOR vert-count: Editable Mesh@#0: 24 vs 28 verts, same bounds and ~same triangles (49 vs 49)

### `Art/Units/Lion/Lion.nif`

- shader: `Art/Units/Lion/Lion_FX.nif`
- units: LION
- art defines: LION
- MODEL geometry: Editable Mesh: same vertex count, max deviation 0.97 (1% of size)
- MODEL skin-bones: Editable Mesh: skinned to 18 bones vs 23

### `Art/Units/Missionary/solar cult euro/hindu_missionary.nif`

- shader: `Art/Units/Missionary/solar cult euro/hindu_missionary_fx.nif`
- units: INQUISITOR_SOLAR_CULT (EUROPEAN style), INQUISITOR_SOLAR_CULT (RUSSIAN style), SOLAR_CULT_MISSIONARY (EUROPEAN style), SOLAR_CULT_MISSIONARY (RUSSIAN style), SOLAR_CULT_REPRESENTATIVE (EUROPEAN style), SOLAR_CULT_REPRESENTATIVE (RUSSIAN style)
- art defines: SOLAR_CULT_MISSIONARY_EURO
- MODEL geometry: Editable Mesh: same vertex count, max deviation 0.90 (1% of size)

### `Art/Units/RI_region_flavor_south_america/SouthAmerica_Scout/scout.nif`

- shader: `Art/Units/RI_region_flavor_south_america/SouthAmerica_Scout/scout_fx.nif`
- units: SCOUT_NATIVE_SOUTH
- art defines: SCOUT_NATIVE_SOUTH
- MODEL mesh-extra: plain has extra mesh "headfeathers1" (30 verts, bounds [-5.3, -1.6, 115.0, 4.2, 8.1, 135.3])

### `Art/Units/Spies/African/AncientSpy/AncientSpy.nif`

- shader: `Art/Units/Spies/African/AncientSpy/AncientSpy_FX.nif`
- units: SPY (AFRICAN style)
- art defines: ANCIENT_SPY_AFRICAN
- MODEL uv: Nazgul Hood: UV mapping differs (max 0.06)

### `Art/Units/Spies/African/ModernSpy/Spy.nif`

- shader: `Art/Units/Spies/African/ModernSpy/Spy_FX.nif`
- units: SPY (AFRICAN style)
- art defines: SPY_AFRICAN
- MODEL texture: Editable Poly@#0 ~ spy_model: plain uses spy_128.dds, fx uses spy_128_fx.dds, spy_128_gloss.dds
- MODEL texture: PolyMesh@#1 ~ PolyMesh@#0: plain uses spy_128.dds, fx uses spy_128_fx.dds

### `Art/Units/Unique/America/LI_Inf_WW2_America/Infantry.nif`

- shader: `Art/Units/Unique/America/LI_Inf_WW2_America/Infantry_FX.nif`
- units: INFANTRY_AMERICA, MOTORIZED_INFANTRY_AMERICA
- art defines: INFANTRY_AMERICA, MOTORIZED_INFANTRY_AMERICA
- MODEL geometry: m1Garand: same vertex count, max deviation 6.31 (8% of size)
- MODEL geometry: m1Garand: same vertex count, max deviation 19.75 (27% of size)

### `Art/Units/Unique/Artstyle_African/LA_Sword_Africa/nubianswordsman.nif`

- shader: `Art/Units/Unique/Artstyle_African/LA_Sword_Africa/nubianswordsman_fx.nif`
- units: SWORDSMAN (AFRICAN style)
- art defines: SWORDSMAN_AFRICAN_EARLY
- MODEL geometry: Editable Mesh@#1: same vertex count, max deviation 1.98 (3% of size)

### `Art/Units/Unique/Artstyle_African/LI_Mount_WW1_Africa/mountaineer.nif`

- shader: `Art/Units/Unique/Artstyle_African/LI_Mount_WW1_Africa/mountaineer_fx.nif`
- units: LIGHT_INFANTRY_WW1 (AFRICAN style)
- art defines: LIGHT_INFANTRY_WW1_AFRICA
- MODEL geometry: Tri Editable Poly@#1 1: same vertex count, max deviation 1.79 (10% of size)
- MODEL geometry: Tri Editable Poly@#1 2: same vertex count, max deviation 3.74 (20% of size)
- MODEL geometry: Tri Editable Poly@#1 0: same vertex count, max deviation 3.33 (22% of size)

### `Art/Units/Unique/Artstyle_Europe/LN_Engineer_Europe/Engineer.nif`

- shader: `Art/Units/Unique/Artstyle_Europe/LN_Engineer_Europe/Engineer_FX.nif`
- units: ENGINEER (EUROPEAN style), ENGINEER (RUSSIAN style), ENGINEER_AMERICA, ENGINEER_ARMENIA, ENGINEER_AUSTRIA, ENGINEER_CELTIC, ENGINEER_DUTCH, ENGINEER_ENGLISH, ENGINEER_FINLAND, ENGINEER_FRANCE, ENGINEER_GERMAN, ENGINEER_POLAND, ENGINEER_PORTUGAL, ENGINEER_ROME, ENGINEER_RUSSIA, ENGINEER_SPAIN, ENGINEER_TEXAS, ENGINEER_UKRAINE, ENGINEER_VIKING
- art defines: ENGINEER_EUROPE
- MODEL geometry: WarriorHead: same vertex count, max deviation 1.08 (4% of size)

### `Art/Units/Unique/Artstyle_LatinAmerica/LS_Bombard_LatAm/Cannon.nif`

- shader: `Art/Units/Unique/Artstyle_LatinAmerica/LS_Bombard_LatAm/Cannon_fx.nif`
- units: BOMBARD_AMERICA
- art defines: BOMBARD_AMERICA
- MODEL geometry: Editable Poly@#2.014: same vertex count, max deviation 4.00 (4% of size)

### `Art/Units/Unique/Artstyle_Mideast/LI_Inf_Mod_Mideast/marine.nif`

- shader: `Art/Units/Unique/Artstyle_Mideast/LI_Inf_Mod_Mideast/marine_fx.nif`
- units: MOBILE_BABYLON, MOBILE_BERBER, MOBILE_CARTHAGE, MOBILE_PERSIA, MODERN_INFANTRY_MIDDLE_EAST
- art defines: MODERN_INFANTRY_MIDDLE_EAST
- MODEL uv: infantry_pasgt: UV mapping differs (max 0.01)

### `Art/Units/Unique/Artstyle_Orient/LA_Explorer_Orient/MongolExplorerfinal.nif`

- shader: `Art/Units/Unique/Artstyle_Orient/LA_Explorer_Orient/MongolExplorerfinal_fx.nif`
- units: EXPLORER (ASIAN style)
- art defines: EXPLORER_ASIAN
- MODEL uv: PolyMesh: UV mapping differs (max 0.02)

### `Art/Units/Unique/Artstyle_Orient/LA_Warrior_Orient/koreanwarriornew2.nif`

- shader: `Art/Units/Unique/Artstyle_Orient/LA_Warrior_Orient/koreanwarriornew2_fx.nif`
- units: WARRIOR_ASIAN
- art defines: WARRIOR_ASIAN
- MODEL geometry: Tri Worker 0: same vertex count, max deviation 4.00 (3% of size)
- MODEL geometry: stone_axe: same vertex count, max deviation 12.80 (26% of size)
- MODEL geometry: Tri Worker 1: same vertex count, max deviation 4.00 (15% of size)

### `Art/Units/Unique/Carthage/Liburn/Trireme.nif`

- shader: `Art/Units/Unique/Carthage/Liburn/Trireme_fx.nif`
- units: TRIREME_CARTHAGE
- art defines: TRIREME_CARTHAGE
- MODEL geometry: Object001: same vertex count, max deviation 3.00 (0% of size)
- MODEL geometry: Trireme:1: same vertex count, max deviation 3.00 (1% of size)
- MODEL geometry: Trireme:0: same vertex count, max deviation 3.00 (1% of size)

### `Art/Units/Unique/Carthage/Sacred_Band/CarthageHeavyCavalryFinal.nif`

- shader: `Art/Units/Unique/Carthage/Sacred_Band/CarthageHeavyCavalryFinal_fx.nif`
- units: HORSE_COMPANION_CARTHAGE
- art defines: HORSE_COMPANION_CARTHAGE
- MODEL uv: Editable Poly@#2: UV mapping differs (max 0.01)

### `Art/Units/Unique/China/CW_Infantry_China/marines.nif`

- shader: `Art/Units/Unique/China/CW_Infantry_China/marines_fx.nif`
- units: CHINESE_MECHANIZED_INFANTRY, COLD_WAR_INFANTRY_CHINA
- art defines: COLD_WAR_INFANTRY_CHINA
- MODEL geometry: Thompson ~ Editable Poly@#0: 259 vs 80 verts, 162 vs 78 tris, bounds [-70.2, -35.6, 58.1, -68.0, 26.0, 76.7] vs [-72.0, -46.0, 61.1, -68.0, 20.3, 75.6]
- MODEL texture: Thompson ~ Editable Poly@#0: plain uses thompson.dds, fx uses marine_128.dds

### `Art/Units/Unique/China/Z-10/z10.nif`

- shader: `Art/Units/Unique/China/Z-10/z10_fx.nif`
- units: MODERN_GUNSHIP_CHINA
- art defines: MODERN_GUNSHIP_CHINA
- MODEL geometry: RearRotor: same vertex count, max deviation 7.00 (14% of size)

### `Art/Units/Unique/Default/LA_Mace/Maceman1.nif`

- shader: `Art/Units/Unique/Default/LA_Mace/Maceman_FX1.nif`
- units: MACEMAN
- art defines: MACEMAN1
- MODEL geometry: Editable Mesh: same vertex count, max deviation 2.82 (4% of size)

### `Art/Units/Unique/Default/LC_Horseman/VikingHvyCavalryArmoredHorse.nif`

- shader: `Art/Units/Unique/Default/LC_Horseman/VikingHvyCavalryArmoredHorse_fx.nif`
- units: HORSEMAN
- art defines: HORSEMAN
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 3.03 (2% of size)

### `Art/Units/Unique/Default/LI_Marine/Marines.nif`

- shader: `Art/Units/Unique/Default/LI_Marine/Marines_FX.nif`
- units: MARINE
- art defines: MARINE
- MODEL uv: us_marine: UV mapping differs (max 0.02)
- MODEL geometry: Basis: same vertex count, max deviation 11.08 (12% of size)
- MODEL geometry: Object001: same vertex count, max deviation 3.54 (24% of size)

### `Art/Units/Unique/Default/LN_Gen_Ind/union_warlord.nif`

- shader: `Art/Units/Unique/Default/LN_Gen_Ind/union_warlord_fx.nif`
- units: GREAT_GENERAL, GREAT_GENERAL_BARBARIAN, GREAT_GENERAL_BARBARIAN_AFRICAN, GREAT_GENERAL_BARBARIAN_NEW_WORLD, GREAT_GENERAL_BRAZIL, GREAT_GENERAL_CELTIC, GREAT_GENERAL_DUTCH, GREAT_GENERAL_EUROPEAN_THE_CRUSADES, GREAT_GENERAL_EUROPEAN_THE_CRUSADES_SECULAR, GREAT_GENERAL_FILIPINO, GREAT_GENERAL_FINLAND, GREAT_GENERAL_GREECE, GREAT_GENERAL_HALYCH_VOLHYNIA, GREAT_GENERAL_HUNGARY, GREAT_GENERAL_ISRAEL, GREAT_GENERAL_KHMER, GREAT_GENERAL_MINOR, GREAT_GENERAL_NUBIA, GREAT_GENERAL_PONTUS, GREAT_GENERAL_PORTUGAL, GREAT_GENERAL_SOUTH_CHINA, GREAT_GENERAL_UKRAINE
- art defines: WARLORD_INDUSTRIAL, WARLORD_INDUSTRIAL_BARBARIAN_AFRICAN, WARLORD_INDUSTRIAL_BARBARIAN_NEW_WORLD
- MODEL geometry: mesh-1: 501 vs 498 verts, 614 vs 614 tris, bounds [-57.8, -16.3, 0.6, 59.9, 16.2, 127.3] vs [-58.5, -16.2, 0.6, 60.5, 16.7, 129.9]

### `Art/Units/Unique/Default/LN_Hindu_Guru/Missionary_General.nif`

- shader: `Art/Units/Unique/Default/LN_Hindu_Guru/Missionary_General_fx.nif`
- units: GURU
- art defines: GURU
- MODEL skin-bones: Editable Poly@#2.005: skinned to 15 bones vs 15

### `Art/Units/Unique/Default/LS_Cannon_Nap/American Foot.nif`

- shader: `Art/Units/Unique/Default/LS_Cannon_Nap/American Foot_fx.nif`
- units: GUN_BATTERY
- art defines: GUN_BATTERY
- MODEL uv: Cannon_Body:0.003: UV mapping differs (max 0.02)

### `Art/Units/Unique/Default/NS_Privateer/Galleon.nif`

- shader: `Art/Units/Unique/Default/NS_Privateer/Galleon_FX.nif`
- units: PRIVATEER
- art defines: PRIVATEER
- MODEL uv: Galleon_Hull: UV mapping differs (max 0.35)
- MODEL mesh-extra: plain has extra mesh "Box01" (18 verts, bounds [-14.7, -369.9, 356.7, 20.2, -165.1, 423.2])
- MODEL mesh-extra: plain has extra mesh "Cannon_left" (87 verts, bounds [31.4, -102.7, 20.9, 70.2, 142.0, 43.0])
- MODEL mesh-extra: plain has extra mesh "Cannon_Right" (84 verts, bounds [-69.8, -102.7, 20.9, -31.4, 142.0, 43.0])

### `Art/Units/Unique/Default/NT_Freighter/steamer.nif`

- shader: `Art/Units/Unique/Default/NT_Freighter/steamer_fx.nif`
- units: STEAMER
- art defines: STEAMER
- MODEL geometry: Transport:0: same vertex count, max deviation 1.00 (1% of size)

### `Art/Units/Unique/Dutch/dutch_frigate/Privateer.nif`

- shader: `Art/Units/Unique/Dutch/dutch_frigate/Privateer_FX.nif`
- units: FRIGATE_DUTCH
- art defines: FRIGATE_DUTCH
- MODEL uv: Privateer_Hull:0: UV mapping differs (max 0.02)

### `Art/Units/Unique/Dutch/dutch_kraweel/Portugal_Carrack.nif`

- shader: `Art/Units/Unique/Dutch/dutch_kraweel/Portugal_Carrack_FX.nif`
- units: CARAVEL_DUTCH
- art defines: CARAVEL_DUTCH
- MODEL mesh-extra: plain has extra mesh "Carrack:0" (44 verts, bounds [-41.0, -175.8, 51.6, 41.2, -66.9, 86.3])

### `Art/Units/Unique/Dutch/dutch_ship_of_the_line/Ship_of_the_Line.nif`

- shader: `Art/Units/Unique/Dutch/dutch_ship_of_the_line/Ship_of_the_Line_FX.nif`
- units: LINE_DUTCH
- art defines: LINE_DUTCH
- MODEL uv: Box01: UV mapping differs (max 0.32)
- MINOR vert-count: Ship_of_the_Line_Hull:0: 1393 vs 1392 verts, same bounds and ~same triangles (1195 vs 1195)

### `Art/Units/Unique/Dutch/LN_Gen_Ren_Dutch/Great_General.nif`

- shader: `Art/Units/Unique/Dutch/LN_Gen_Ren_Dutch/Great_General_fx.nif`
- units: GREAT_GENERAL_DUTCH
- art defines: WARLORD_RENAISSANCE_DUTCH
- MODEL geometry: Object001: same vertex count, max deviation 1.99 (3% of size)
- MODEL texture: Object001: plain uses officer18swe.dds, fx uses sword.dds, sword_gloss.dds

### `Art/Units/Unique/Egypt/LN_Worker_Ancient_Egypt/worker.nif`

- shader: `Art/Units/Unique/Egypt/LN_Worker_Ancient_Egypt/worker_fx.nif`
- units: WORKER_EGYPT
- art defines: WORKER_ANCIENT_EGYPT
- MODEL uv: Worker: UV mapping differs (max 0.02)

### `Art/Units/Unique/Egypt/Sherden_Swordsman/Sherden_Swordsman_B.nif`

- shader: `Art/Units/Unique/Egypt/Sherden_Swordsman/Sherden_Swordsman_B_FX.nif`
- units: EGYPT_SHERDEN
- art defines: EGYPT_SHERDEN
- MODEL uv: Editable Poly: UV mapping differs (max 0.05)

### `Art/Units/Unique/French/LA_FootKnight_France/Unique_Sumerian_Vulture1.nif`

- shader: `Art/Units/Unique/French/LA_FootKnight_France/Unique_Sumerian_Vulture_fx1.nif`
- units: FOOT_KNIGHT_FRANCE
- art defines: FOOT_KNIGHT_FRANCE1
- MODEL texture: Object001: plain uses knight_france1.dds, fx uses knight_france.dds, knight_france_gloss.dds

### `Art/Units/Unique/French/LA_FootKnight_France/Unique_Sumerian_Vulture2.nif`

- shader: `Art/Units/Unique/French/LA_FootKnight_France/Unique_Sumerian_Vulture_fx2.nif`
- units: FOOT_KNIGHT_FRANCE
- art defines: FOOT_KNIGHT_FRANCE2
- MODEL texture: Object001: plain uses knight_france2.dds, fx uses knight_france.dds, knight_france_gloss.dds

### `Art/Units/Unique/French/LN_Gen_Ren_France/Great_General.nif`

- shader: `Art/Units/Unique/French/LN_Gen_Ren_France/Great_General_fx.nif`
- units: GREAT_GENERAL_FRANCE
- art defines: WARLORD_RENAISSANCE_FRANCE
- MODEL geometry: Object001: same vertex count, max deviation 1.99 (3% of size)
- MODEL texture: Object001: plain uses officer18swe.dds, fx uses sword.dds, sword_gloss.dds

### `Art/Units/Unique/French/NS_Sloop_France/frigate.nif`

- shader: `Art/Units/Unique/French/NS_Sloop_France/frigate_fx.nif`
- units: SLOOP_FRANCE
- art defines: SLOOP_FRANCE
- MODEL geometry: Object37: same vertex count, max deviation 23.12 (4% of size)
- MODEL geometry: Rectangle07: same vertex count, max deviation 26.91 (6% of size)

### `Art/Units/Unique/Hungary/hungarian_quinquereme/trireme.nif`

- shader: `Art/Units/Unique/Hungary/hungarian_quinquereme/trireme_fx.nif`
- units: TRIREME_HUNGARY
- art defines: TRIREME_HUNGARY
- MODEL uv: mesh-3: UV mapping differs (max 0.01)

### `Art/Units/Unique/Hungary/hungarian_shipoftheline/ship_of_the_line.nif`

- shader: `Art/Units/Unique/Hungary/hungarian_shipoftheline/ship_of_the_line_fx.nif`
- units: LINE_HUNGARY
- art defines: LINE_HUNGARY
- MODEL uv: Ship_of_the_Line_Hull:0: UV mapping differs (max 0.34)
- MODEL uv: Box01: UV mapping differs (max 0.32)

### `Art/Units/Unique/Hungary/hungary_rifleman/rifleman.nif`

- shader: `Art/Units/Unique/Hungary/hungary_rifleman/rifleman_fx.nif`
- units: RIFLEMAN_HUNGARY
- art defines: RIFLEMAN_HUNGARY
- MODEL geometry: Editable Mesh ~ Editable Mesh.011: 61 vs 135 verts, 52 vs 209 tris, bounds [-8.9, -65.1, -2.3, 6.8, 30.7, 3.9] vs [-10.0, -77.2, -3.4, 8.6, 27.7, 5.4]
- MODEL texture: Editable Mesh ~ Editable Mesh.011: plain uses rifleman_128.dds, fx uses brownbesstexture.dds

### `Art/Units/Unique/Hungary/LI_Inf_WW1_Hungary/InfantryAustria.nif`

- shader: `Art/Units/Unique/Hungary/LI_Inf_WW1_Hungary/InfantryAustria_fx.nif`
- units: WW1_INFANTRY_HUNGARY
- art defines: WW1_INFANTRY_HUNGARY
- MODEL uv: PolyMesh@#0: UV mapping differs (max 0.21)

### `Art/Units/Unique/Hungary/LN_Gen_Ren_Hungary/Great_General.nif`

- shader: `Art/Units/Unique/Hungary/LN_Gen_Ren_Hungary/Great_General_fx.nif`
- units: GREAT_GENERAL_HUNGARY
- art defines: WARLORD_RENAISSANCE_HUNGARY
- MODEL geometry: Object001: same vertex count, max deviation 1.99 (3% of size)
- MODEL texture: Object001: plain uses officer18swe.dds, fx uses sword.dds, sword_gloss.dds

### `Art/Units/Unique/inca/Inca Maceman/incanquechua.nif`

- shader: `Art/Units/Unique/inca/Inca Maceman/incanquechua_fx.nif`
- units: MACEMAN_INCA
- art defines: MACEMAN_INCA
- MODEL geometry: slinger_shield_age4Shape_0: same vertex count, max deviation 3.28 (5% of size)

### `Art/Units/Unique/inca/Inca Maceman_v1/incanquechua.nif`

- shader: `Art/Units/Unique/inca/Inca Maceman_v1/incanquechua_fx.nif`
- units: MACEMAN_INCA
- art defines: MACEMAN_INCA_V1
- MODEL geometry: slinger_shield_age4Shape_0: same vertex count, max deviation 3.28 (5% of size)

### `Art/Units/Unique/inca/Inca Maceman_v2/incanquechua.nif`

- shader: `Art/Units/Unique/inca/Inca Maceman_v2/incanquechua_fx.nif`
- units: MACEMAN_INCA
- art defines: MACEMAN_INCA_V2
- MODEL geometry: slinger_shield_age4Shape_0: same vertex count, max deviation 3.28 (5% of size)

### `Art/Units/Unique/Mali/Mali_horse_archer/HorseArcher_African.nif`

- shader: `Art/Units/Unique/Mali/Mali_horse_archer/HorseArcher_African_FX.nif`
- units: HORSE_ARCHER (AFRICAN style), HORSE_ARCHER_MALI
- art defines: HORSE_ARCHER_MALI
- MODEL geometry: Scout_Man:1 ~ Warrior_Body: 552 vs 363 verts, 612 vs 500 tris, bounds [-58.1, -16.7, 0.3, 58.3, 19.7, 132.2] vs [-58.2, -12.6, -2.3, 58.1, 13.2, 117.7]
- MODEL texture: Scout_Man:1 ~ Warrior_Body: plain uses scout_128.dds, fx uses warrior_greco_roman.dds
- MODEL skin-bones: Scout_Man:1 ~ Warrior_Body: skinned to 16 bones vs 19

### `Art/Units/Unique/Mongol/early_mongol_horsearcher/horsearcher.nif`

- shader: `Art/Units/Unique/Mongol/early_mongol_horsearcher/horsearcher_fx.nif`
- units: HORSE_ARCHER_MONGOL, MONGOL_TREBUCHET, THE_HORDE
- art defines: HORSE_ARCHER_MONGOL
- MODEL uv: HorseArcher_Rider: UV mapping differs (max 0.07)

### `Art/Units/Unique/Nubia/LN_Worker_Ancient_Nubia/worker.nif`

- shader: `Art/Units/Unique/Nubia/LN_Worker_Ancient_Nubia/worker_fx.nif`
- units: WORKER_NUBIA
- art defines: WORKER_ANCIENT_NUBIA
- MODEL uv: Worker: UV mapping differs (max 0.02)

### `Art/Units/Unique/Ottoman/Ottoman_WarElephant/warelephant.nif`

- shader: `Art/Units/Unique/Ottoman/Ottoman_WarElephant/warelephant_fx.nif`
- units: WAR_ELEPHANT_OTTOMAN
- art defines: WAR_ELEPHANT_OTTOMAN
- MODEL geometry: HeadPeice ~ Editable Mesh@#0 0: 451 vs 281 verts, 317 vs 222 tris, bounds [-50.5, -74.7, 123.3, 49.3, 98.2, 291.1] vs [-46.6, -76.8, 168.0, 48.6, 86.3, 273.6]
- MODEL skin-bones: HeadPeice ~ Editable Mesh@#0 0: skinned to 1 bones vs 1

### `Art/Units/Unique/Ottoman/Turkish Shortswordsman/TurkishSwordsman.nif`

- shader: `Art/Units/Unique/Ottoman/Turkish Shortswordsman/TurkishSwordsman_fx.nif`
- units: HYAPIST_OTTOMAN
- art defines: HYAPIST_OTTOMAN
- MODEL uv: Editable Poly@#0..016: UV mapping differs (max 0.02)

### `Art/Units/Unique/Persia/Archer_Persian/PersianArcher.nif`

- shader: `Art/Units/Unique/Persia/Archer_Persian/PersianArcher_fx.nif`
- units: ARCHER_PERSIAN
- art defines: ARCHER_PERSIAN
- MODEL uv: Tri PerisainImmortal01 0: UV mapping differs (max 0.99)
- MODEL geometry: Editable Mesh@#0: same vertex count, max deviation 2.52 (4% of size)
- MODEL geometry: Editable Mesh: same vertex count, max deviation 3.10 (6% of size)

### `Art/Units/Unique/Persia/Archer_Persian_v1/PersianArcher.nif`

- shader: `Art/Units/Unique/Persia/Archer_Persian_v1/PersianArcher_fx.nif`
- units: ARCHER_PERSIAN
- art defines: ARCHER_PERSIAN_V1
- MODEL uv: Tri PerisainImmortal01 0: UV mapping differs (max 0.99)
- MODEL geometry: Editable Mesh@#0: same vertex count, max deviation 2.52 (4% of size)
- MODEL geometry: Editable Mesh: same vertex count, max deviation 3.10 (6% of size)

### `Art/Units/Unique/Persia/Archer_Persian_v2/PersianArcher.nif`

- shader: `Art/Units/Unique/Persia/Archer_Persian_v2/PersianArcher_fx.nif`
- units: ARCHER_PERSIAN
- art defines: ARCHER_PERSIAN_V2
- MODEL uv: Tri PerisainImmortal01 0: UV mapping differs (max 0.99)
- MODEL geometry: Editable Mesh@#0: same vertex count, max deviation 2.52 (4% of size)
- MODEL geometry: Editable Mesh: same vertex count, max deviation 3.10 (6% of size)

### `Art/Units/Unique/Poland/LN_Gen_Ren_Poland/Great_General.nif`

- shader: `Art/Units/Unique/Poland/LN_Gen_Ren_Poland/Great_General_fx.nif`
- units: GREAT_GENERAL_POLAND
- art defines: WARLORD_RENAISSANCE_POLAND
- MODEL geometry: Object001: same vertex count, max deviation 1.99 (3% of size)
- MODEL texture: Object001: plain uses officer18swe.dds, fx uses sword.dds, sword_gloss.dds

### `Art/Units/Unique/Poland/Poland_Mount_WW1/mountaineer.nif`

- shader: `Art/Units/Unique/Poland/Poland_Mount_WW1/mountaineer_fx.nif`
- units: LIGHT_INFANTRY_WW1_POLAND
- art defines: LIGHT_INFANTRY_WW1_POLAND
- MODEL geometry: Tri Editable Mesh.01 1: same vertex count, max deviation 2.26 (3% of size)
- MODEL geometry: Rifleman: 817 vs 737 verts, 1004 vs 912 tris, bounds [-57.1, -13.9, -1.0, 57.3, 18.0, 124.7] vs [-57.1, -13.9, -1.0, 57.3, 12.7, 123.0]

### `Art/Units/Unique/Pontus/Militia pontus/spearman.nif`

- shader: `Art/Units/Unique/Pontus/Militia pontus/spearman_fx.nif`
- units: MILITIA_PONTUS
- art defines: MILITIA_PONTUS
- MODEL geometry: Editable Mesh: same vertex count, max deviation 3.46 (7% of size)
- MINOR vert-count: Editable Poly@#1: 366 vs 355 verts, same bounds and ~same triangles (474 vs 474)

### `Art/Units/Unique/Portugal/LN_Gen_Ren_Portugal/Great_General.nif`

- shader: `Art/Units/Unique/Portugal/LN_Gen_Ren_Portugal/Great_General_fx.nif`
- units: GREAT_GENERAL_BRAZIL, GREAT_GENERAL_ISRAEL, GREAT_GENERAL_KHMER, GREAT_GENERAL_NUBIA, GREAT_GENERAL_PORTUGAL
- art defines: WARLORD_RENAISSANCE_PORTUGAL
- MODEL geometry: Object001: same vertex count, max deviation 1.99 (3% of size)
- MODEL texture: Object001: plain uses officer18swe.dds, fx uses sword.dds, sword_gloss.dds

### `Art/Units/Unique/Portugal/Portugal_Carrack/Portugal_Carrack.nif`

- shader: `Art/Units/Unique/Portugal/Portugal_Carrack/Portugal_Carrack_FX.nif`
- units: CARRACK_PORTUGAL
- art defines: CARRACK_PORTUGAL
- MODEL geometry: Carrack_Rigging01: same vertex count, max deviation 473.35 (91% of size)
- MODEL geometry: Carrack:0: same vertex count, max deviation 26.20 (5% of size)
- MODEL geometry: Carrack:1: same vertex count, max deviation 13.25 (6% of size)

### `Art/Units/Unique/Roman/Praetorian/Praetorian.nif`

- shader: `Art/Units/Unique/Roman/Praetorian/Praetorian_fx.nif`
- units: SWORDSMAN_ROME
- art defines: SWORDSMAN_ROME
- MODEL geometry: Editable Mesh: same vertex count, max deviation 5.97 (9% of size)
- MODEL geometry: Object01: same vertex count, max deviation 4.10 (7% of size)

### `Art/Units/Unique/Roman/rquinquereme/EE2_Decareme2.nif`

- shader: `Art/Units/Unique/Roman/rquinquereme/EE2_Decareme2_Fx.nif`
- units: TRIREME_ROME
- art defines: TRIREME_ROME
- MODEL geometry: Mesh_Ship: 2526 vs 2518 verts, 1734 vs 1734 tris, bounds [-154.8, -185.7, -34.0, 154.8, 163.9, 233.3] vs [-154.8, -185.7, -33.7, 154.8, 163.9, 209.4]

### `Art/Units/Unique/Shared/NS_Galley_Mediterranean/EE2_AncientMerchant.nif`

- shader: `Art/Units/Unique/Shared/NS_Galley_Mediterranean/EE2_AncientMerchant_FX.nif`
- units: GALLEY_MEDITERRANEAN
- art defines: GALLEY_MEDITERRANEAN
- MODEL geometry: _Mesh_Boat: same vertex count, max deviation 43.40 (14% of size)

### `Art/Units/Unique/Shared/NS_Trireme_Mediterranean/EE2_Trireme.nif`

- shader: `Art/Units/Unique/Shared/NS_Trireme_Mediterranean/EE2_Trireme_FX.nif`
- units: TRIREME_MEDITERRANEAN
- art defines: TRIREME_MEDITERRANEAN
- MODEL geometry: Mesh_Trireme: same vertex count, max deviation 6.00 (2% of size)

### `Art/Units/Unique/South China/expeditionary/marine.nif`

- shader: `Art/Units/Unique/South China/expeditionary/marine_fx.nif`
- units: MARINE_SOUTH_CHINA
- art defines: MARINE_SOUTH_CHINA
- MODEL uv: infantry: UV mapping differs (max 0.01)

### `Art/Units/Unique/Spain/LN_Gen_Ren_Spain/Great_General.nif`

- shader: `Art/Units/Unique/Spain/LN_Gen_Ren_Spain/Great_General_fx.nif`
- units: GREAT_GENERAL_MEXICO, GREAT_GENERAL_SPAIN
- art defines: WARLORD_RENAISSANCE_SPAIN
- MODEL geometry: Object001: same vertex count, max deviation 1.99 (3% of size)
- MODEL texture: Object001: plain uses officer18swe.dds, fx uses sword.dds, sword_gloss.dds

### `Art/Units/Unique/Venice/LN_Gen_Ren_Venice/Great_General.nif`

- shader: `Art/Units/Unique/Venice/LN_Gen_Ren_Venice/Great_General_fx.nif`
- units: GREAT_GENERAL_VENICE
- art defines: WARLORD_RENAISSANCE_VENICE
- MODEL geometry: Object001: same vertex count, max deviation 1.99 (3% of size)
- MODEL texture: Object001: plain uses officer18swe.dds, fx uses sword.dds, sword_gloss.dds

### `Art/Units/Unique/Viking/LN_Gen_Ren_Viking/Great_General.nif`

- shader: `Art/Units/Unique/Viking/LN_Gen_Ren_Viking/Great_General_fx.nif`
- units: GREAT_GENERAL_VIKING
- art defines: WARLORD_RENAISSANCE_VIKING
- MODEL geometry: Object001: same vertex count, max deviation 1.99 (3% of size)
- MODEL texture: Object001: plain uses officer18swe.dds, fx uses sword.dds, sword_gloss.dds

### `Art/Units/Unique/Zulu/Gunship Rooivalk/ah64.nif`

- shader: `Art/Units/Unique/Zulu/Gunship Rooivalk/ah64_fx.nif`
- units: MODERN_GUNSHIP_ZULU
- art defines: MODERN_GUNSHIP_ZULU
- MODEL uv: Poligono01:0: UV mapping differs (max 2.15)

### `Art/Units/Unique/Zulu/Pikeman_African/Pikeman_African.nif`

- shader: `Art/Units/Unique/Zulu/Pikeman_African/Pikeman_African_FX.nif`
- units: PIKEMAN_ZULU, ZULU_SANGOMA
- art defines: PIKEMAN_ZULU
- MODEL geometry: Editable Mesh: same vertex count, max deviation 1.97 (5% of size)
- MINOR vert-count: Hunterstuff: 204 vs 202 verts, same bounds and ~same triangles (236 vs 236)
- MINOR vert-count: MaliSkirmisher 0: 91 vs 89 verts, same bounds and ~same triangles (112 vs 112)
- MINOR vert-count: Editable Poly: 38 vs 36 verts, same bounds and ~same triangles (32 vs 32)
- MINOR vert-count: Editable Poly: 38 vs 36 verts, same bounds and ~same triangles (32 vs 32)

### `Art/Units/Unique/Zulu/Pikeman_African/Pikeman_African.nif`

- shader: `Art/Units/Unique/Zulu/Pikeman_African/Pikeman_African_FX1.nif`
- units: PIKEMAN_ZULU
- art defines: PIKEMAN_ZULU_V1
- MODEL texture: Hunter: plain uses ranger.dds, fx uses ranger_gloss.dds, ranger_v1.dds
- MODEL geometry: Editable Mesh: same vertex count, max deviation 1.97 (5% of size)
- MODEL texture: Editable Mesh: plain uses spearman_european_shield.dds, fx uses spearman_european_shield_gloss.dds, spearman_european_shield_v1.dds

### `Art/Units/Unique/Zulu/Pikeman_African/Pikeman_African.nif`

- shader: `Art/Units/Unique/Zulu/Pikeman_African/Pikeman_African_FX2.nif`
- units: PIKEMAN_ZULU
- art defines: PIKEMAN_ZULU_V2
- MODEL texture: Hunter: plain uses ranger.dds, fx uses ranger_gloss.dds, ranger_v2.dds
- MODEL geometry: Editable Mesh: same vertex count, max deviation 1.97 (5% of size)
- MODEL texture: Editable Mesh: plain uses spearman_european_shield.dds, fx uses spearman_european_shield_gloss.dds, spearman_european_shield_v2.dds

### `Art/Units/Unique/Zulu/zulu_swordsman/african_swordsman.nif`

- shader: `Art/Units/Unique/Zulu/zulu_swordsman/african_swordsman_fx.nif`
- units: SWORDSMAN_ZULU
- art defines: SWORDSMAN_ZULU
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 30.21 (47% of size)
- MINOR vert-count: Jaguar_Body:0: 490 vs 478 verts, same bounds and ~same triangles (542 vs 542)
- MINOR vert-count: Editable Poly: 87 vs 59 verts, same bounds and ~same triangles (62 vs 62)

### `Art/Units/Unique/Zulu/zulu_swordsman_v1/african_swordsman.nif`

- shader: `Art/Units/Unique/Zulu/zulu_swordsman_v1/african_swordsman_fx.nif`
- units: SWORDSMAN_ZULU
- art defines: SWORDSMAN_ZULU_V1
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 30.21 (47% of size)

### `Art/Units/Unique/Zulu/zulu_swordsman_v2/african_swordsman.nif`

- shader: `Art/Units/Unique/Zulu/zulu_swordsman_v2/african_swordsman_fx.nif`
- units: SWORDSMAN_ZULU
- art defines: SWORDSMAN_ZULU_V2
- MODEL geometry: Editable Poly@#0: same vertex count, max deviation 30.21 (47% of size)

## MINOR (34)

### `Art/Units/Maceman/Maceman.nif`

- shader: `Art/Units/Maceman/Maceman_FX.nif`
- units: MACEMAN
- art defines: MACEMAN
- MINOR vert-order: Editable Mesh@#0: same vertices, reordered
- MINOR vert-order: Editable Mesh@#1: same vertices, reordered

### `Art/Units/Missionary/atenism_missionary/hindu_missionary.nif`

- shader: `Art/Units/Missionary/atenism_missionary/hindu_missionary_fx.nif`
- units: SOLAR_CULT_MISSIONARY_ATENISM, SOLAR_CULT_REPRESENTATIVE_ATENISM
- art defines: SOLAR_CULT_MISSIONARY_ATENISM
- MINOR vert-order: Hindu Missionary Body: same vertices, reordered

### `Art/Units/Missionary/atenism_missionary_africa/hindu_missionary.nif`

- shader: `Art/Units/Missionary/atenism_missionary_africa/hindu_missionary_fx.nif`
- units: SOLAR_CULT_MISSIONARY_ATENISM (AFRICAN style), SOLAR_CULT_REPRESENTATIVE_ATENISM (AFRICAN style)
- art defines: SOLAR_CULT_MISSIONARY_ATENISM_AFRICAN
- MINOR vert-order: Hindu Missionary Body: same vertices, reordered

### `Art/Units/Spearman/Spearman.nif`

- shader: `Art/Units/Spearman/Spearman_FX.nif`
- units: SPEARMAN
- art defines: SPEARMAN
- MINOR vert-count: Editable Poly: 40 vs 43 verts, same bounds and ~same triangles (32 vs 32)
- MINOR vert-count: Editable Poly@#0: 40 vs 43 verts, same bounds and ~same triangles (32 vs 32)

### `Art/Units/Unique/Arabia/LN_Great_Spy_Arabia/Great_Spy_Ancient.nif`

- shader: `Art/Units/Unique/Arabia/LN_Great_Spy_Arabia/Great_Spy_Ancient_fx.nif`
- units: GREAT_SPY_ARABIA, GREAT_SPY_ARMENIA, GREAT_SPY_BABYLON, GREAT_SPY_BERBER, GREAT_SPY_CARTHAGE, GREAT_SPY_DRAVIDIAN, GREAT_SPY_EGYPT, GREAT_SPY_INDIA, GREAT_SPY_ISRAEL, GREAT_SPY_MUGHAL, GREAT_SPY_OTTOMAN, GREAT_SPY_TRANSOXIANA
- art defines: ANCIENT_GREAT_SPY_MIDDLE_EAST
- MINOR vert-count: Editable Poly@#0..001: 587 vs 593 verts, same bounds and ~same triangles (725 vs 725)

### `Art/Units/Unique/Artstyle_Mideast/LA_Scout_Mideast/ArabicAncientScoutFinal.nif`

- shader: `Art/Units/Unique/Artstyle_Mideast/LA_Scout_Mideast/ArabicAncientScoutFinal_fx.nif`
- units: SCOUT_ARABIAN
- art defines: SCOUT_ARABIAN
- MINOR vert-count: Editable Poly@#0...00: 534 vs 542 verts, same bounds and ~same triangles (684 vs 684)

### `Art/Units/Unique/Celt/Clyddabre/warrior.nif`

- shader: `Art/Units/Unique/Celt/Clyddabre/warrior_fx.nif`
- units: HYAPIST_CELT
- art defines: HYAPIST_CELT
- MINOR vert-count: Warrior_Body: 446 vs 447 verts, same bounds and ~same triangles (547 vs 547)

### `Art/Units/Unique/China/LN_Gen_Ren_China/Great_General.nif`

- shader: `Art/Units/Unique/China/LN_Gen_Ren_China/Great_General_fx.nif`
- units: GREAT_GENERAL_CHINA, GREAT_GENERAL_KOREA, GREAT_GENERAL_SOUTH_CHINA
- art defines: WARLORD_RENAISSANCE_CHINA
- MINOR vert-count: spc_huangShape_0: 1348 vs 1322 verts, same bounds and ~same triangles (1770 vs 1770)

### `Art/Units/Unique/Default/LA_Mace/Maceman.nif`

- shader: `Art/Units/Unique/Default/LA_Mace/Maceman_FX.nif`
- units: MACEMAN
- art defines: MACEMAN2
- MINOR vert-count: Editable Mesh@#0: 24 vs 28 verts, same bounds and ~same triangles (40 vs 40)

### `Art/Units/Unique/Default/LA_Scout/Settler_Scout.nif`

- shader: `Art/Units/Unique/Default/LA_Scout/Settler_Scout_FX.nif`
- units: SCOUT
- art defines: SCOUT_CAUCASIAN
- MINOR vert-count: Settler_male: 384 vs 385 verts, same bounds and ~same triangles (496 vs 496)

### `Art/Units/Unique/Dutch/Dutch_Clyddabre/warrior.nif`

- shader: `Art/Units/Unique/Dutch/Dutch_Clyddabre/warrior_fx.nif`
- units: HYAPIST_NETHERLANDS
- art defines: HYAPIST_NETHERLANDS
- MINOR vert-count: Warrior_Body: 446 vs 447 verts, same bounds and ~same triangles (547 vs 547)

### `Art/Units/Unique/Egypt/egyptian_cannon/egyptiancannon.nif`

- shader: `Art/Units/Unique/Egypt/egyptian_cannon/egyptiancannon_fx.nif`
- units: CANNON_EGYPT
- art defines: CANNON_EGYPT
- MINOR vert-count: Editable Poly@#0..024: 570 vs 572 verts, same bounds and ~same triangles (822 vs 822)

### `Art/Units/Unique/England/NS_SotL_England/Ship_of_the_line.nif`

- shader: `Art/Units/Unique/England/NS_SotL_England/Ship_of_the_line_fx.nif`
- units: LINE_ENGLAND
- art defines: LINE_ENGLAND
- MINOR vert-count: Ship_of_the_Line_Hull:0: 1393 vs 1392 verts, same bounds and ~same triangles (1195 vs 1195)

### `Art/Units/Unique/England/NU_MOW/Man_O_War.nif`

- shader: `Art/Units/Unique/England/NU_MOW/Man_O_War_fx.nif`
- units: ENGLAND_MOW
- art defines: ENGLAND_MOW
- MINOR vert-count: Man_O_War_Hull:0: 1696 vs 1695 verts, same bounds and ~same triangles (1414 vs 1414)

### `Art/Units/Unique/India/LA_Scout_India/HarrappanScout.nif`

- shader: `Art/Units/Unique/India/LA_Scout_India/HarrappanScout_fx.nif`
- units: SCOUT_INDIAN
- art defines: SCOUT_INDIAN
- MINOR vert-count: Editable Poly@#0..199: 500 vs 507 verts, same bounds and ~same triangles (652 vs 652)

### `Art/Units/Unique/India/sukhoi_PAK_FA/JetFighter.nif`

- shader: `Art/Units/Unique/India/sukhoi_PAK_FA/JetFighter_fx.nif`
- units: ADVANCED_COMBAT_AICRAFT_INDIA
- art defines: ADVANCED_COMBAT_AICRAFT_INDIA
- MINOR vert-order: Editable Mesh: same vertices, reordered
- MINOR vert-order: Editable Poly@#1: same vertices, reordered

### `Art/Units/Unique/Japan/LN_Worker_Ancient_Japan/Japanese_Worker.nif`

- shader: `Art/Units/Unique/Japan/LN_Worker_Ancient_Japan/Japanese_Worker_fx.nif`
- units: WORKER_JAPAN
- art defines: WORKER_ANCIENT_JAPAN
- MINOR vert-count: Worker: 665 vs 734 verts, same bounds and ~same triangles (806 vs 806)

### `Art/Units/Unique/Portugal/Foot_knight_Portugal/HeavySwordsman.nif`

- shader: `Art/Units/Unique/Portugal/Foot_knight_Portugal/HeavySwordsman_FX.nif`
- units: FOOT_KNIGHT_PORTUGAL
- art defines: FOOT_KNIGHT_PORTUGAL
- MINOR vert-count: ByzantineCataphract: 470 vs 471 verts, same bounds and ~same triangles (614 vs 614)

### `Art/Units/Unique/Portugal/galleon_portugal/galleon.nif`

- shader: `Art/Units/Unique/Portugal/galleon_portugal/galleon_fx.nif`
- units: MERCHANTMAN_PORTUGAL
- art defines: MERCHANTMAN_PORTUGAL
- MINOR vert-count: Galleon_Hull: 1146 vs 1107 verts, same bounds and ~same triangles (945 vs 945)

### `Art/Units/Unique/Portugal/wargalleon_portugal/galleon.nif`

- shader: `Art/Units/Unique/Portugal/wargalleon_portugal/galleon_fx.nif`
- units: FRIGATE_PORTUGAL
- art defines: FRIGATE_PORTUGAL
- MINOR vert-count: Galleon_Hull: 1146 vs 1107 verts, same bounds and ~same triangles (945 vs 945)

### `Art/Units/Unique/Russia/LC_Chariot_Russia/Chariot.nif`

- shader: `Art/Units/Unique/Russia/LC_Chariot_Russia/Chariot_fx.nif`
- units: CHARIOT_RUSSIA
- art defines: CHARIOT_RUSSIA
- MINOR vert-count: Rifleman_Body.003: 563 vs 553 verts, same bounds and ~same triangles (731 vs 731)

### `Art/Units/Unique/Russia/NS_Frigate_Russia/frigate.nif`

- shader: `Art/Units/Unique/Russia/NS_Frigate_Russia/frigate_fx.nif`
- units: FRIGATE_RUSSIA
- art defines: FRIGATE_RUSSIA
- MINOR vert-count: Frigate_Hull: 1278 vs 1262 verts, same bounds and ~same triangles (1118 vs 1118)

### `Art/Units/Unique/Russia/NS_Merchantman_Russia/galleon.nif`

- shader: `Art/Units/Unique/Russia/NS_Merchantman_Russia/galleon_fx.nif`
- units: MERCHANTMAN_RUSSIA
- art defines: MERCHANTMAN_RUSSIA
- MINOR vert-count: Galleon_Hull: 1146 vs 1107 verts, same bounds and ~same triangles (945 vs 945)

### `Art/Units/Unique/Shared/LA_Scout_Nordic/Roman_Scout.nif`

- shader: `Art/Units/Unique/Shared/LA_Scout_Nordic/Roman_Scout_fx.nif`
- units: SCOUT_NORDIC
- art defines: SCOUT_NORDIC
- MINOR vert-count: mesh1: 1124 vs 928 verts, same bounds and ~same triangles (1284 vs 1284)

### `Art/Units/Unique/Shared/LN_Worker_Ancient_Hispanic/Worker.nif`

- shader: `Art/Units/Unique/Shared/LN_Worker_Ancient_Hispanic/Worker_FX.nif`
- units: WORKER_BERBER, WORKER_CARTHAGE, WORKER_PORTUGAL, WORKER_SPAIN
- art defines: WORKER_ANCIENT_EUROPE_SOUTH
- MINOR vert-order: Worker: same vertices, reordered

### `Art/Units/Unique/Siberia/scout_siberia/Mongol_Scout.nif`

- shader: `Art/Units/Unique/Siberia/scout_siberia/Mongol_Scout_FX.nif`
- units: SCOUT_SIBERIA
- art defines: SCOUT_SIBERIA
- MINOR vert-count: Editable Mesh: 560 vs 529 verts, same bounds and ~same triangles (620 vs 620)

### `Art/Units/Unique/South China/Chinese_flamethrower/Hwacha.nif`

- shader: `Art/Units/Unique/South China/Chinese_flamethrower/Hwacha_FX.nif`
- units: SOUTH_CHINA_PEN_HUO_QI
- art defines: SOUTH_CHINA_PEN_HUO_QI
- MINOR vert-count: DrawCall_0000: 540 vs 541 verts, same bounds and ~same triangles (305 vs 305)
- MINOR vert-count: Hwacha_Pilot: 416 vs 432 verts, same bounds and ~same triangles (516 vs 516)

### `Art/Units/Unique/Spain/trade_galleon/galleon.nif`

- shader: `Art/Units/Unique/Spain/trade_galleon/galleon_fx.nif`
- units: MERCHANTMAN_SPAIN
- art defines: MERCHANTMAN_SPAIN
- MINOR vert-count: Galleon_Hull: 1146 vs 1107 verts, same bounds and ~same triangles (945 vs 945)

### `Art/Units/Unique/Unused Native/Tupi/skirmisher_tupi/african_spearman.nif`

- shader: `Art/Units/Unique/Unused Native/Tupi/skirmisher_tupi/african_spearman_fx.nif`
- units: (no unit found; art define only)
- art defines: SKIRMISHER_TUPI
- MINOR vert-count: Scout_Man:1: 552 vs 542 verts, same bounds and ~same triangles (612 vs 612)

### `Art/Units/Unique/Zulu/Knight_Zulu/Knight_African.nif`

- shader: `Art/Units/Unique/Zulu/Knight_Zulu/Knight_African_FX.nif`
- units: KNIGHT_ZULU
- art defines: KNIGHT_ZULU
- MINOR vert-count: Zulu_Impi_body: 367 vs 363 verts, same bounds and ~same triangles (294 vs 294)
- MINOR vert-count: Heavy_CavalryHorse: 423 vs 417 verts, same bounds and ~same triangles (495 vs 495)
- MINOR vert-count: HeavyCavalry: 422 vs 412 verts, same bounds and ~same triangles (470 vs 470)
- MINOR vert-count: Modern_Tycoon 0: 59 vs 52 verts, same bounds and ~same triangles (70 vs 70)
- MINOR vert-count: tower_shield: 76 vs 60 verts, same bounds and ~same triangles (64 vs 64)

### `Art/Units/Unique/Zulu/Knight_Zulu_v1/Knight_African.nif`

- shader: `Art/Units/Unique/Zulu/Knight_Zulu_v1/Knight_African_FX.nif`
- units: KNIGHT_ZULU
- art defines: KNIGHT_ZULU_V1
- MINOR vert-count: Zulu_Impi_body: 367 vs 363 verts, same bounds and ~same triangles (294 vs 294)
- MINOR vert-count: Heavy_CavalryHorse: 423 vs 417 verts, same bounds and ~same triangles (495 vs 495)
- MINOR vert-count: HeavyCavalry: 422 vs 412 verts, same bounds and ~same triangles (470 vs 470)
- MINOR vert-count: Modern_Tycoon 0: 59 vs 52 verts, same bounds and ~same triangles (70 vs 70)
- MINOR vert-count: tower_shield: 76 vs 60 verts, same bounds and ~same triangles (64 vs 64)

### `Art/Units/Unique/Zulu/Knight_Zulu_v2/Knight_African.nif`

- shader: `Art/Units/Unique/Zulu/Knight_Zulu_v2/Knight_African_FX.nif`
- units: KNIGHT_ZULU
- art defines: KNIGHT_ZULU_V2
- MINOR vert-count: Zulu_Impi_body: 367 vs 363 verts, same bounds and ~same triangles (294 vs 294)
- MINOR vert-count: Heavy_CavalryHorse: 423 vs 417 verts, same bounds and ~same triangles (495 vs 495)
- MINOR vert-count: HeavyCavalry: 422 vs 412 verts, same bounds and ~same triangles (470 vs 470)
- MINOR vert-count: Modern_Tycoon 0: 59 vs 52 verts, same bounds and ~same triangles (70 vs 70)
- MINOR vert-count: tower_shield: 76 vs 60 verts, same bounds and ~same triangles (64 vs 64)

### `Art/Units/Unique/Zulu/Zulu_Line_Early/rifleman.nif`

- shader: `Art/Units/Unique/Zulu/Zulu_Line_Early/rifleman_fx.nif`
- units: FUSILIER_ZULU
- art defines: FUSILIER_ZULU_EARLY
- MINOR vert-count: mesh-0: 2069 vs 2035 verts, same bounds and ~same triangles (1969 vs 1969)

### `Art/Units/Wolf/Wolf.nif`

- shader: `Art/Units/Wolf/Wolf_FX.nif`
- units: WOLF
- art defines: WOLF
- MINOR vert-order: Wolf: same vertices, reordered
