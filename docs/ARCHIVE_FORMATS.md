# Archives
Little endian. Verified on build GoW-4757534: 597 WADs, 2,256,684 indexed entries.

## WAD
A flat list of 0x60-byte headers, each followed by its data padded to 16 bytes.

| Offset | Field |
|---|---|
| 0x00 | u16 group |
| 0x02 | u16 type |
| 0x04 | u32 size |
| 0x08 | 16-byte GUID |
| 0x18 | name, 0x38 bytes |
| 0x50 | 16 bytes, preserved, meaning unknown |

Groups 2 and 3 open and close a list of references that belongs to the entry before it. Type meanings are in RESOURCE_FORMATS.md.

## Texpack
`.texpack` with `.texpack.toc`. TOC: u32 data start, block count, block-info offset, texture count at 0x20; 24-byte texture records at 0x38; 32-byte linked block records.

## Lodpack
`.lodpack` with `.toc`: group count, member count, 24-byte groups at 0x10, then 24-byte members. Holds streamed mesh data by 64-bit hash.

## Not parsed
Shaderpack; audio (`.wem`, `.sbp`). No proprietary decompression library is needed for the formats used here.
