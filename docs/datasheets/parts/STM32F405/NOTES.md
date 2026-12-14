# STM32F405 — Key Notes

Source: https://www.st.com/resource/en/reference_manual/dm00031020-stm32f4xx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf

Curated facts used by this project. Cite page/table numbers from the PDF.
Prefer adding findings here over re-reading the full datasheet.

## Key specs

| Parameter | Value | Page |
|-----------|-------|------|
| F405 flash sectors 0–3 | Four 16 KiB sectors, `0x08000000`–`0x0800FFFF` | RM0090 Rev 23, p. 75, Table 5 |
| F405 flash sector 4 | 64 KiB, `0x08010000`–`0x0801FFFF` | RM0090 Rev 23, p. 75, Table 5 |
| F405 flash sectors 5–11 | Seven 128 KiB sectors, `0x08020000`–`0x080FFFFF` | RM0090 Rev 23, p. 75, Table 5 |

## Project usage / gotchas

- The F405 has one flash bank. Do not assume the dual-bank read-while-write
  capability described for F42x/F43x also applies to the F405 (p. 76).
