# Known limitations
- Effect parameters and damage or hit-window fields are not decoded; see EFFECT_FORMATS.md and COMBAT_DATA.md.
- Lighting is a studio setup, not the game's. No frame of the running game was compared.
- No cloth, hair or fur simulation yet. Those joints follow the animation only; PHY data is preserved.
- Pose drivers (muscle and corrective shapes) are preserved, not evaluated.
- Hands stay open in some clips; Thor's hammer is not attached; transparent eye layers are not drawn.
- Helheim Zeus and young Kratos have no original color texture.
- JA: see the unchecked items in JA_EXPORT.md and NICJK_COMPATIBILITY.md. A character with GOW clips and 1024 textures is about 75 MB.
- Reading the game from a slow disk dominates: a full Kratos package took over three minutes and about 1.3 GB.
- Only build GoW-4757534 was tested. Ragnarok is not supported.
