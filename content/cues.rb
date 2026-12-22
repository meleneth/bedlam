# Original procedural recipes. Ruby executes only on the build host.
sound :plasma_discharge, category: :weapon, duration_ms: 320, variants: 8, seed: 42, variation: 0.12 do
  layer :saw, duration_ms: 240, from_hz: 1650, to_hz: 120, gain: 0.32, release_ms: 185, lowpass_hz: 3400, drive: 0.6
  layer :sine, duration_ms: 150, from_hz: 240, to_hz: 55, gain: 0.38, release_ms: 135, fm_hz: 130, fm_index: 1.8
  layer :white, duration_ms: 65, gain: 0.22, release_ms: 60, lowpass_hz: 5500
  layer :sine, offset_ms: 48, duration_ms: 260, from_hz: 620, to_hz: 135, gain: 0.11, release_ms: 230
end

sound :ion_cannon, category: :weapon, duration_ms: 470, variants: 6, seed: 311, variation: 0.07 do
  layer :sine, duration_ms: 450, from_hz: 95, to_hz: 39, gain: 0.55, release_ms: 390, fm_hz: 47, fm_index: 4.0
  layer :triangle, duration_ms: 150, from_hz: 620, to_hz: 90, gain: 0.26, release_ms: 133, drive: 1.8
  layer :pink, duration_ms: 270, gain: 0.33, release_ms: 265, lowpass_hz: 2400
end

sound :rail_impulse, category: :weapon, duration_ms: 240, variants: 8, seed: 88, variation: 0.09 do
  layer :white, duration_ms: 35, gain: 0.55, attack_ms: 1, release_ms: 34, drive: 1.3
  layer :sine, duration_ms: 190, from_hz: 150, to_hz: 40, gain: 0.5, release_ms: 175
  layer :square, offset_ms: 20, duration_ms: 160, from_hz: 2200, to_hz: 850, gain: 0.12, release_ms: 142, lowpass_hz: 4600
end

sound :shield_hit, category: :impact, duration_ms: 330, variants: 6, seed: 21, variation: 0.14 do
  layer :sine, duration_ms: 330, from_hz: 820, to_hz: 390, gain: 0.28, release_ms: 320, fm_hz: 360, fm_index: 2.5
  layer :sine, duration_ms: 240, from_hz: 1270, to_hz: 590, gain: 0.20, release_ms: 230
  layer :pink, duration_ms: 190, gain: 0.25, release_ms: 180, lowpass_hz: 3000
end

sound :shield_fracture, category: :impact, duration_ms: 780, variants: 6, seed: 92, variation: 0.1 do
  layer :white, duration_ms: 160, gain: 0.38, release_ms: 150, lowpass_hz: 9000
  layer :sine, duration_ms: 740, from_hz: 1440, to_hz: 350, gain: 0.23, release_ms: 690, fm_hz: 144, fm_index: 3.4
  layer :sine, offset_ms: 90, duration_ms: 450, from_hz: 2330, to_hz: 920, gain: 0.18, release_ms: 440
  layer :pink, offset_ms: 110, duration_ms: 580, gain: 0.24, release_ms: 540, lowpass_hz: 1800
end

sound :hull_impact, category: :impact, duration_ms: 430, variants: 10, seed: 100, variation: 0.18 do
  layer :sine, duration_ms: 320, from_hz: 155, to_hz: 45, gain: 0.52, release_ms: 295
  layer :pink, duration_ms: 410, gain: 0.48, release_ms: 400, lowpass_hz: 1500, drive: 0.8
  layer :triangle, duration_ms: 95, from_hz: 750, to_hz: 230, gain: 0.25, release_ms: 90
end

sound :boost_ignition, category: :vehicle, duration_ms: 720, variants: 4, seed: 18, variation: 0.06 do
  layer :saw, duration_ms: 700, from_hz: 70, to_hz: 510, gain: 0.30, attack_ms: 80, release_ms: 180, lowpass_hz: 2700
  layer :pink, duration_ms: 720, gain: 0.40, attack_ms: 160, release_ms: 190, lowpass_hz: 3900
  layer :sine, duration_ms: 680, from_hz: 75, to_hz: 280, gain: 0.28, attack_ms: 30, release_ms: 180
end

# A three-part escalating klaxon: midrange saw + dissonant FM horn,
# low body and a sharp attack. The last longer burst calls for immediate action.
sound :incoming_warning, category: :vehicle, duration_ms: 760, variants: 2, seed: 56, variation: 0.025 do
  layer :saw, duration_ms: 190, from_hz: 510, to_hz: 735, gain: 0.52, attack_ms: 5, release_ms: 35, lowpass_hz: 4500, drive: 1.2
  layer :sine, duration_ms: 190, from_hz: 780, to_hz: 1110, gain: 0.23, attack_ms: 5, release_ms: 35, fm_hz: 190, fm_index: 2.6
  layer :square, duration_ms: 190, from_hz: 255, to_hz: 365, gain: 0.18, attack_ms: 8, release_ms: 40, lowpass_hz: 2100
  layer :pink, duration_ms: 155, gain: 0.22, attack_ms: 3, release_ms: 140, lowpass_hz: 2000
  layer :white, duration_ms: 42, gain: 0.18, attack_ms: 1, release_ms: 40, lowpass_hz: 7500

  layer :saw, offset_ms: 235, duration_ms: 175, from_hz: 615, to_hz: 875, gain: 0.55, attack_ms: 4, release_ms: 30, lowpass_hz: 4900, drive: 1.3
  layer :sine, offset_ms: 235, duration_ms: 175, from_hz: 920, to_hz: 1320, gain: 0.25, attack_ms: 4, release_ms: 30, fm_hz: 225, fm_index: 2.9
  layer :square, offset_ms: 235, duration_ms: 175, from_hz: 305, to_hz: 435, gain: 0.20, attack_ms: 6, release_ms: 36, lowpass_hz: 2400
  layer :pink, offset_ms: 235, duration_ms: 150, gain: 0.23, attack_ms: 3, release_ms: 140, lowpass_hz: 2300
  layer :white, offset_ms: 235, duration_ms: 38, gain: 0.18, attack_ms: 1, release_ms: 36, lowpass_hz: 8000

  layer :saw, offset_ms: 445, duration_ms: 305, from_hz: 735, to_hz: 1020, gain: 0.61, attack_ms: 3, release_ms: 60, lowpass_hz: 5300, drive: 1.5
  layer :sine, offset_ms: 445, duration_ms: 305, from_hz: 1120, to_hz: 1530, gain: 0.30, attack_ms: 3, release_ms: 60, fm_hz: 255, fm_index: 3.2
  layer :square, offset_ms: 445, duration_ms: 305, from_hz: 370, to_hz: 510, gain: 0.21, attack_ms: 5, release_ms: 75, lowpass_hz: 2550
  layer :pink, offset_ms: 445, duration_ms: 290, gain: 0.27, attack_ms: 3, release_ms: 260, lowpass_hz: 2500
  layer :white, offset_ms: 445, duration_ms: 60, gain: 0.23, attack_ms: 1, release_ms: 58, lowpass_hz: 8600
end

sound :menu_select, category: :ui, duration_ms: 95, variants: 3, seed: 13, variation: 0.035 do
  layer :triangle, duration_ms: 70, from_hz: 690, to_hz: 900, gain: 0.23, release_ms: 60
  layer :sine, offset_ms: 20, duration_ms: 75, from_hz: 1500, to_hz: 1800, gain: 0.12, release_ms: 68
end

sound :menu_denied, category: :ui, duration_ms: 210, variants: 3, seed: 91, variation: 0.035 do
  layer :square, duration_ms: 205, from_hz: 210, to_hz: 120, gain: 0.22, release_ms: 70, lowpass_hz: 1000
  layer :sine, duration_ms: 190, from_hz: 167, to_hz: 95, gain: 0.18, release_ms: 95
end

sound :crystal_pickup, category: :reward, duration_ms: 380, variants: 5, seed: 129, variation: 0.045 do
  layer :sine, duration_ms: 320, from_hz: 660, to_hz: 660, gain: 0.20, release_ms: 285
  layer :sine, offset_ms: 65, duration_ms: 315, from_hz: 990, to_hz: 990, gain: 0.19, release_ms: 270
  layer :sine, offset_ms: 120, duration_ms: 260, from_hz: 1320, to_hz: 1320, gain: 0.16, release_ms: 240, fm_hz: 11, fm_index: 0.8
end

sound :critical_hit, category: :reward, duration_ms: 450, variants: 6, seed: 87, variation: 0.07 do
  layer :white, duration_ms: 65, gain: 0.29, release_ms: 60, lowpass_hz: 7200
  layer :sine, duration_ms: 250, from_hz: 290, to_hz: 50, gain: 0.49, release_ms: 225
  layer :sine, offset_ms: 85, duration_ms: 355, from_hz: 1175, to_hz: 1568, gain: 0.18, release_ms: 315, fm_hz: 180, fm_index: 1.1
end

sound :arc_charge, category: :ability, duration_ms: 1100, variants: 4, seed: 101, variation: 0.08 do
  layer :sine, duration_ms: 1050, from_hz: 100, to_hz: 1250, gain: 0.36, attack_ms: 500, release_ms: 80, fm_hz: 95, fm_index: 2.8
  layer :white, offset_ms: 550, duration_ms: 520, gain: 0.22, attack_ms: 390, release_ms: 50, lowpass_hz: 4300
  layer :sine, offset_ms: 930, duration_ms: 170, from_hz: 1600, to_hz: 240, gain: 0.3, release_ms: 150
end

sound :frost_shatter, category: :ability, duration_ms: 600, variants: 7, seed: 990, variation: 0.12 do
  layer :white, duration_ms: 220, gain: 0.35, release_ms: 215, lowpass_hz: 10500
  layer :sine, duration_ms: 600, from_hz: 2390, to_hz: 1250, gain: 0.17, release_ms: 570, fm_hz: 640, fm_index: 1.7
  layer :sine, offset_ms: 50, duration_ms: 490, from_hz: 3140, to_hz: 2490, gain: 0.11, release_ms: 480
end
