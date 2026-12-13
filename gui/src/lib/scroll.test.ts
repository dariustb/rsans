import { describe, expect, it } from "vitest";
import { planScroll, rubberbandLeft, scrollOffsetAt, type ScrollPlan } from "./scroll";

// The same layout as the engine's scroll tests (tests/rsans_ass.t.cpp): the
// lyrics start at 1155 on a 1920-tall video with 60 between lines, so 11 fit
// above the bottom margin and the sung line is kept on row 3
const TOP = 1155;
const HEIGHT = 1920;
const LINE_HEIGHT = 60;

// A line every half second, each sung for 400ms, in a 10.5s song
function lineStarts(count: number): number[] {
  return Array.from({ length: count }, (_, i) => i * 500);
}

function plan(starts: number[], lyricsEnd = 9900, songEnd = 10_500, rubberband = true): ScrollPlan {
  return planScroll(starts, lyricsEnd, songEnd, TOP, HEIGHT, LINE_HEIGHT, rubberband);
}

describe("planScroll", () => {
  it("doesn't scroll lines that fit", () => {
    expect(plan(lineStarts(11))).toEqual({ visibleLines: 11, overflows: false, steps: [{ startMs: 0, offset: 0 }] });
  });

  it("opens on the first lines and doesn't scroll untimed lyrics", () => {
    const result = plan(new Array(20).fill(0));
    expect(result.overflows).toBe(true);
    expect(result.steps).toEqual([{ startMs: 0, offset: 0 }]);
  });

  it("shows at least one line however little room there is", () => {
    expect(planScroll(lineStarts(3), 1400, 1500, 1900, HEIGHT, LINE_HEIGHT).visibleLines).toBe(1);
  });

  it("starts further down, and rubberbands back there at the very end", () => {
    const { steps } = plan(lineStarts(20), 9900, 15_000);
    expect(steps[0]).toEqual({ startMs: 0, offset: -3 });
    expect(steps[1].startMs).toBe(9900);
    expect(steps[1].offset).toBeCloseTo(16.8);
    expect(steps.find((step) => step.startMs === 13_500)?.offset).toBeCloseTo(17.8); // Still until the return
    expect(Math.min(...steps.map(({ offset }) => offset))).toBeLessThan(-4); // Overshoots by more than a line
    expect(steps[steps.length - 1]).toEqual({ startMs: 15_000, offset: -3 });
  });

  it("shortens the return to keep some time still after the last word", () => {
    const { steps } = plan(lineStarts(20), 9900, 12_000);
    expect(steps.find((step) => step.startMs === 11_500)?.offset).toBeCloseTo(17.8);
    expect(steps[steps.length - 1]).toEqual({ startMs: 12_000, offset: -3 });
  });

  it("stays where the last words leave it without rubberband", () => {
    const { steps } = plan(lineStarts(20), 9900, 15_000, false);
    expect(steps.every(({ offset }) => offset >= -3)).toBe(true);
    expect(steps[steps.length - 1].offset).toBeCloseTo(17.8);
  });

  it("slows to a stop by the end when there's no time to go back", () => {
    const { steps } = plan(lineStarts(20), 9900, 9950);
    expect(steps.every(({ offset }) => offset >= -3)).toBe(true);
    expect(steps[steps.length - 1].offset).toBeCloseTo(17.8);
  });
});

describe("rubberbandLeft", () => {
  it("snaps back past the start, swings back and lands on it", () => {
    expect(rubberbandLeft(0)).toBe(1);
    expect(rubberbandLeft(0.4)).toBeLessThan(-0.1);
    expect(rubberbandLeft(0.8)).toBeGreaterThan(0);
    expect(rubberbandLeft(1)).toBeCloseTo(0, 10);
  });
});

describe("scrollOffsetAt", () => {
  const twenty = plan(lineStarts(20));

  it("has each line a third of the way down as it starts", () => {
    for (let line = 0; line < 20; line++) {
      expect(line - scrollOffsetAt(twenty, line * 500)).toBeCloseTo(3);
    }
  });

  it("scrolls at one speed until the last word", () => {
    expect(scrollOffsetAt(twenty, 1250) - scrollOffsetAt(twenty, 1000)).toBeCloseTo(0.5);
    expect(scrollOffsetAt(twenty, 9750) - scrollOffsetAt(twenty, 9500)).toBeCloseTo(0.5);
  });

  it("fits the speed to lines that come unevenly", () => {
    const starts = lineStarts(20);
    starts[5] = 2000; // Early, with the fifth
    const uneven = plan(starts);
    const speed = scrollOffsetAt(uneven, 1000) - scrollOffsetAt(uneven, 0);
    expect(scrollOffsetAt(uneven, 9000) - scrollOffsetAt(uneven, 8000)).toBeCloseTo(speed);
  });

  it("rests after the last word, then is back where it opened when the song ends", () => {
    const long = plan(lineStarts(20), 9900, 15_000);
    expect(scrollOffsetAt(long, 10_900)).toBeCloseTo(17.8);
    expect(scrollOffsetAt(long, 13_000)).toBeCloseTo(17.8);
    expect(scrollOffsetAt(long, 15_000)).toBe(-3);
    expect(scrollOffsetAt(long, 60_000)).toBe(-3);
    expect(scrollOffsetAt(twenty, 10_500)).toBe(-3);
  });

  it("doesn't move a plan that doesn't scroll", () => {
    expect(scrollOffsetAt(plan(lineStarts(2)), 5000)).toBe(0);
  });
});
