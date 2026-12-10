const NOTE_NAMES = ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'];

export function tunerNote(midiNote) {
  if (!Number.isInteger(midiNote)) return { name: '—', octave: '' };
  const index = ((midiNote % 12) + 12) % 12;
  return { name: NOTE_NAMES[index], octave: Math.floor(midiNote / 12) - 1 };
}

export function tunerKey(lane, slot) {
  return `${lane}:${slot}`;
}