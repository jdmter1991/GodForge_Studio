# Textures
Texture entries hold a GNF-style header; pixel data is inline or streamed from a texpack by 64-bit hash. Data is swizzled block-compressed (BC1 to BC7) or plain, and is unswizzled on load. `godforge extract` and `export-material` write a DDS with the untouched compressed blocks and a decoded PNG.

Baked maps are filled outward past UV borders and inside cut-out hair, so mipmaps do not pull black into beards and furs.

Volume textures (type 10) are plain and tightly packed. Cubemaps (type 11) store eight layers per mip, BC6H.
