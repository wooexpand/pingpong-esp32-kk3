// Launch presets for the two friction wheels.
// upper is the top wheel on GPIO14, lower is the bottom wheel on GPIO15.
// Values are PWM duty percents, not measured RPM, and still need a real-ball calibration.
// flat keeps both wheels equal. topspin runs the upper wheel faster.
// backspin runs the lower wheel faster.
export const PRESETS = {
  flat: { upper: 70, lower: 70 },
  topspin: { upper: 95, lower: 55 },
  backspin: { upper: 55, lower: 95 },
} as const;

export type Mode = 'flat' | 'topspin' | 'backspin' | 'custom';

// Highlight a preset button only on an exact match. Any other pair is "custom".
export function modeOf(upper: number, lower: number): Mode {
  if (upper === PRESETS.flat.upper && lower === PRESETS.flat.lower) return 'flat';
  if (upper === PRESETS.topspin.upper && lower === PRESETS.topspin.lower) return 'topspin';
  if (upper === PRESETS.backspin.upper && lower === PRESETS.backspin.lower) return 'backspin';
  return 'custom';
}
