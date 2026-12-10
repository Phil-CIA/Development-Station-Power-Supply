# AW9523B — Key Notes

Source: https://cdn-shop.adafruit.com/product-files/4886/AW9523+English+Datasheet.pdf

Curated facts used by this project. Cite page/table numbers from the PDF.
Prefer adding findings here over re-reading the full datasheet.

## Key specs

| Parameter | Value | Page |
|-----------|-------|------|
| INTN | Active-low open-drain; input changes generate interrupts after 8 µs deglitch | 11 |
| Interrupt acknowledgment | Reading GPIO_INPUT_A clears the P0 interrupt; GPIO_INPUT_B clears P1 | 11 |
| P0 interrupt enable | Register 06H: 0 enables, 1 disables each pin's interrupt | 18 |
| P1 interrupt enable | Register 07H: same polarity; reset default enables all pins | 18 |

## Project usage / gotchas

- Reading P0 for a diagnostic is not electrically passive: it acknowledges
  the P0 interrupt. Process the sample through the normal fault/event path.
- A latched P1 interrupt holds INTN low until P1 (01H) is read; reading P0 does
  not clear it. Rev-D bench, 2026-12-10: INT stuck low from the regulator U5.

