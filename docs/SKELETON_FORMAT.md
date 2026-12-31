# Skeletons
Object resource: u16 joint count at 0x0C, float parameter count at 0x12; offsets at 0x18 (GUIDs), 0x1C (matrices), 0x24 (names, 0x38 bytes each); 8-byte records at 0x28.

| Character | Joints |
|---|---|
| Kratos | 1,099 |
| Atreus | 529 |
| Thor | 430 |
| Helheim Zeus | 173 |
| Helheim young Kratos | 171 |

Joint names are shared by all five rigs (`JOPelvis1`, `JOBack1`-`3`, `JONeck1`, `JOHead1`, ...). Weapons attach to `JOMeleeWeapon1`, `JORightBladeWeapon1`, `JOLeftBladeWeapon1`, `JOshieldWeapon1`, `JOMimirWeapon1`, `JOBowWeapon1`, `JOQuiverWeapon1` and `JOKnifeWeapon1`. Rigs without inverse bind matrices (shield, axe) store their vertices in joint space, so the matrix is the identity. Confirmed by the folded shield: with the inverse rest transform its parts spread apart.
