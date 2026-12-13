// How the lyrics scroll when there are more lines than fit below the header.
// The same plan as the engine's (Ass::planScroll in rsans_ass.cpp), so the
// preview moves the lines as the video does.

export const LYRICS_BOTTOM_MARGIN = 75; // Below the lowest line that scrolling shows

export const RETURN_MS = 1500; // How long the lyrics take to rubberband back to the start, at the end of the video
export const MIN_RETURN_MS = 500; // As short as the return gets, to keep BREATHING_MS after the last word
export const BREATHING_MS = 2000; // Kept still after the last word, as far as there's time, before the return
export const STOP_MS = 1000; // How long the lyrics take to slow to a stop after the last word
const RETURN_STEPS = 24; // Straight slides the return is made of
const STOP_STEPS = 4; // Straight slides the stop is made of, easing out

// How much of the way back is still to go, part way (0 to 1) through the
// return: snapping back, overshooting the start and settling on it as a
// stretched rubber band does, exactly there at the end
export function rubberbandLeft(progress: number): number {
  const DAMPING = 5; // How quickly the swings die down
  const SWINGS = 2.5; // Half swings: it crosses the start at 0.2 and 0.6, and lands at 1
  return Math.exp(-DAMPING * progress) * Math.cos(SWINGS * Math.PI * progress);
}

// Subtitle times are in hundredths of a second
const roundToCs = (ms: number) => Math.round(ms / 10) * 10;

// From startMs, the lyrics are moved up by offset lines (less than 0 is
// further down); between steps they glide steadily from one offset to the next
export type ScrollStep = { startMs: number; offset: number };

export type ScrollPlan = {
  visibleLines: number;
  overflows: boolean; // More lines than fit: they're cut off at the bottom margin
  steps: ScrollStep[]; // Only one, at 0 with offset 0, when nothing scrolls
};

// They scroll at one speed while they're sung, fitted to when the lines start
// so the line being sung stays about a third of the way down: the first lines
// start further down, and the last ones carry on up. After the last word they
// slow to a stop and stay there to be read; then, at the very end and if
// rubberband is on, they rubberband back to where they started, so the video
// loops seamlessly. lineStarts is when each line's first word starts; lyricsEnd is
// when the last word ends.
export function planScroll(
  lineStarts: number[],
  lyricsEnd: number,
  songEnd: number,
  top: number,
  videoHeight: number,
  lineHeight: number,
  rubberband = true,
): ScrollPlan {
  const still: ScrollStep[] = [{ startMs: 0, offset: 0 }];
  const visibleLines = Math.max(1, Math.floor((videoHeight - LYRICS_BOTTOM_MARGIN - top) / lineHeight));
  const overflows = lineStarts.length > visibleLines;
  if (!overflows) {
    return { visibleLines, overflows, steps: still };
  }

  // The straight line nearest each line's start (lines not timed yet, which
  // start at 0, left out), as lines per millisecond
  const starts = lineStarts.flatMap((ms, line) => (ms > 0 ? [{ ms, line }] : []));
  if (starts.length < 2) {
    return { visibleLines, overflows, steps: still }; // Untimed lyrics open on the first lines and don't scroll
  }
  const meanMs = starts.reduce((sum, { ms }) => sum + ms, 0) / starts.length;
  const meanLine = starts.reduce((sum, { line }) => sum + line, 0) / starts.length;
  const spread = starts.reduce((sum, { ms }) => sum + (ms - meanMs) ** 2, 0);
  const together = starts.reduce((sum, { ms, line }) => sum + (ms - meanMs) * (line - meanLine), 0);
  if (spread <= 0 || together <= 0) {
    return { visibleLines, overflows, steps: still };
  }
  const linesPerMs = together / spread;
  const focusRow = Math.floor(visibleLines / 3);
  const offsetAt = (ms: number) => meanLine + (ms - meanMs) * linesPerMs - focusRow;

  const lyricsStop = roundToCs(lyricsEnd);
  // Where they'd be without the return: gliding on after the last word, slowing to a stop
  const settledAt = (ms: number) => {
    if (ms <= lyricsStop) {
      return offsetAt(ms);
    }
    const progress = Math.min(1, (ms - lyricsStop) / STOP_MS);
    return offsetAt(lyricsStop) + linesPerMs * STOP_MS * (progress - (progress * progress) / 2);
  };
  const opening = offsetAt(0);
  const steps: ScrollStep[] = [{ startMs: 0, offset: opening }];
  if (lyricsStop <= 0) {
    return { visibleLines, overflows, steps };
  }

  // The return ends with the song, shortened if need be to leave BREATHING_MS
  // after the last word; with too little time for it, there's none
  const returnStart = roundToCs(
    songEnd - Math.min(RETURN_MS, Math.max(MIN_RETURN_MS, songEnd - lyricsStop - BREATHING_MS)),
  );
  const returnMs = songEnd - returnStart;
  const returns = rubberband && songEnd > 0 && returnStart >= lyricsStop && returnMs > 0;

  steps.push({ startMs: lyricsStop, offset: offsetAt(lyricsStop) });
  for (let step = 1; step <= STOP_STEPS; step++) {
    const at = roundToCs(lyricsStop + (STOP_MS * step) / STOP_STEPS);
    if (returns && at >= returnStart) {
      break;
    }
    steps.push({ startMs: at, offset: settledAt(at) });
  }
  if (!returns) {
    return { visibleLines, overflows, steps };
  }
  const closing = settledAt(returnStart);
  if (returnStart > steps[steps.length - 1].startMs) {
    steps.push({ startMs: returnStart, offset: closing });
  }
  for (let step = 1; step <= RETURN_STEPS; step++) {
    const progress = step / RETURN_STEPS;
    const at = step === RETURN_STEPS ? songEnd : roundToCs(returnStart + returnMs * progress);
    const left = step === RETURN_STEPS ? 0 : rubberbandLeft(progress);
    steps.push({ startMs: at, offset: opening + (closing - opening) * left });
  }
  return { visibleLines, overflows, steps };
}

// How many lines the lyrics are moved up at a moment, part way between steps
export function scrollOffsetAt(plan: ScrollPlan, ms: number): number {
  const { steps } = plan;
  let i = 0;
  while (i + 1 < steps.length && steps[i + 1].startMs <= ms) {
    i++;
  }
  if (i + 1 === steps.length) {
    return steps[i].offset;
  }
  const from = steps[i];
  const to = steps[i + 1];
  return from.offset + ((to.offset - from.offset) * (ms - from.startMs)) / (to.startMs - from.startMs);
}
