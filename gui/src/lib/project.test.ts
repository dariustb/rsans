import { describe, expect, it } from "vitest";
import { defaultProject, renumberRhymeGroups, rhymeNeighbour, shownLineOf, shownPiecesOf, validateForExport, type ProjectFile, type Token } from "./project";

function fieldsWithErrors(project: ProjectFile): string[] {
  return validateForExport(project).map((error) => error.field);
}

describe("text colors", () => {
  it("can be left out, for black", () => {
    const fields = fieldsWithErrors(defaultProject());
    expect(fields).not.toContain("header.textColor");
    expect(fields).not.toContain("layout.textColor");
  });

  it("accept #RRGGBB colors", () => {
    const project = defaultProject();
    project.header.textColor = "#FFFFFF";
    project.layout.textColor = "#1a2b3c";
    const fields = fieldsWithErrors(project);
    expect(fields).not.toContain("header.textColor");
    expect(fields).not.toContain("layout.textColor");
  });

  it("report anything else, as the engine does", () => {
    const project = defaultProject();
    project.header.textColor = "white";
    project.layout.textColor = "#FFF";
    const errors = validateForExport(project);
    expect(errors).toContainEqual({ field: "header.textColor", message: "must be a #RRGGBB color, got: white" });
    expect(errors).toContainEqual({ field: "layout.textColor", message: "must be a #RRGGBB color, got: #FFF" });
  });
});

describe("shownPiecesOf", () => {
  const word = (text: string, extra: Partial<Token> = {}): Token => ({
    id: 0,
    text,
    startMs: 1000,
    endMs: 2000,
    lineIndex: 0,
    rhymeIndex: 2,
    ...extra,
  });
  const shown = (token: Token) => shownPiecesOf(token).map(({ text, group }) => [text, group]);

  it("highlights a plain word whole", () => {
    expect(shown(word("hello"))).toEqual([["hello", 2]]);
  });

  it("leaves quotes and punctuation at either end plain", () => {
    expect(shown(word('"Hello,"'))).toEqual([
      ['"', null],
      ["Hello", 2],
      [',"', null],
    ]);
    expect(shown(word("(yeah)!"))).toEqual([
      ["(", null],
      ["yeah", 2],
      [")!", null],
    ]);
  });

  it("keeps punctuation inside the word highlighted", () => {
    expect(shown(word("don't."))).toEqual([
      ["don't", 2],
      [".", null],
    ]);
  });

  it("counts digits and accented letters as part of the word", () => {
    expect(shown(word("¿Qué?"))).toEqual([
      ["¿", null],
      ["Qué", 2],
      ["?", null],
    ]);
    expect(shown(word("“Love…”"))).toEqual([
      ["“", null],
      ["Love", 2],
      ["…”", null],
    ]);
    expect(shown(word("「愛」。"))).toEqual([
      ["「", null],
      ["愛", 2],
      ["」。", null],
    ]);
    expect(shown(word("'99"))).toEqual([
      ["'", null],
      ["99", 2],
    ]);
  });

  it("doesn't highlight a word with no letters or digits", () => {
    expect(shown(word(","))).toEqual([[",", null]]);
    expect(shown(word("—"))).toEqual([["—", null]]);
  });

  it("trims the punctuation from the parts at the word's ends, keeping their timing", () => {
    const token = word('"Super|stition."', {
      text: '"Superstition."',
      parts: [
        { from: 0, to: 6, rhymeIndex: null, offsetMs: 0 },
        { from: 6, to: 15, rhymeIndex: 4, offsetMs: 500 },
      ],
    });
    expect(shownPiecesOf(token)).toEqual([
      { text: '"Super', group: null, startMs: 1000 },
      { text: "stition", group: 4, startMs: 1500 },
      { text: '."', group: null, startMs: 1500 },
    ]);
  });
});

describe("renumberRhymeGroups", () => {
  const word = (rhymeIndex: number | null, extra: Partial<Token> = {}): Token => ({
    id: 0,
    text: "Superstition",
    startMs: 0,
    endMs: 1000,
    lineIndex: 0,
    rhymeIndex,
    ...extra,
  });
  const groups = (tokens: Token[]) => tokens.map((t) => (t.parts ? t.parts.map((p) => p.rhymeIndex) : t.rhymeIndex));

  it("numbers groups in the order they first come up", () => {
    const tokens = [word(null), word(2), word(0), word(2), word(1), word(0)];
    expect(renumberRhymeGroups(tokens)).toBe(true);
    expect(groups(tokens)).toEqual([null, 0, 1, 0, 2, 1]);
  });

  it("moves a new group that starts first to the front, shifting the rest down", () => {
    const tokens = [word(3), word(0), word(1), word(0), word(2)];
    renumberRhymeGroups(tokens);
    expect(groups(tokens)).toEqual([0, 1, 2, 1, 3]);
  });

  it("counts the parts of words, in order", () => {
    const parts = [
      { from: 0, to: 5, rhymeIndex: 4, offsetMs: 0 },
      { from: 5, to: 12, rhymeIndex: 1, offsetMs: 400 },
    ];
    const tokens = [word(1, { parts }), word(4)];
    renumberRhymeGroups(tokens);
    expect(groups(tokens)).toEqual([[0, 1], 0]);
  });

  it("leaves groups already in order alone", () => {
    const tokens = [word(0), word(1), word(0), word(null), word(2)];
    expect(renumberRhymeGroups(tokens)).toBe(false);
    expect(groups(tokens)).toEqual([0, 1, 0, null, 2]);
  });
});

describe("shownLineOf", () => {
  const word = (text: string, rhymeIndex: number | null, startMs: number, extra: Partial<Token> = {}): Token => ({
    id: 0,
    text,
    startMs,
    endMs: startMs + 500,
    lineIndex: 0,
    rhymeIndex,
    joinBefore: true,
    ...extra,
  });
  const shown = (tokens: Token[]) =>
    shownLineOf(tokens).map(({ pieces, gapBefore }) => [gapBefore && [gapBefore.group, gapBefore.startMs], pieces.map((p) => [p.text, p.group, p.startMs])]);

  it("leaves words apart that don't ask to join", () => {
    expect(shown([word("cat", 0, 0), word("hat", 0, 1000, { joinBefore: undefined })])).toEqual([
      [null, [["cat", 0, 0]]],
      [null, [["hat", 0, 1000]]],
    ]);
  });

  it("joins a word to the one before in its group, over their punctuation, once both are on", () => {
    expect(shown([word("cat,", 0, 0), word('"hat"', 0, 1000)])).toEqual([
      [null, [["cat", 0, 0], [",", 0, 1000]]],
      [[0, 1000], [['"', 0, 1000], ["hat", 0, 1000], ['"', null, 1000]]],
    ]);
  });

  it("joins across a comma word, and from a word's last part", () => {
    const superstition = word("Superstition", null, 0, {
      parts: [
        { from: 0, to: 5, rhymeIndex: null, offsetMs: 0 },
        { from: 5, to: 12, rhymeIndex: 1, offsetMs: 300 },
      ],
    });
    expect(shown([superstition, word(",", null, 400), word("mission", 1, 1000)])).toEqual([
      [null, [["Super", null, 0], ["stition", 1, 300]]],
      [[1, 1000], [[",", 1, 1000]]],
      [[1, 1000], [["mission", 1, 1000]]],
    ]);
  });

  it("doesn't join different groups, or past a word in none", () => {
    const result = shown([word("cat", 0, 0), word("bat", 1, 1000), word("no", null, 2000), word("sat", 1, 3000)]);
    expect(result.map(([gap]) => gap)).toEqual([null, null, null, null]);
  });
});

describe("rhymeNeighbour", () => {
  const word = (text: string, rhymeIndex: number | null, lineIndex = 0): Token => ({ id: 0, text, startMs: 0, endMs: 500, lineIndex, rhymeIndex });
  const tokens = [word("cat", 0), word(",", null), word("hat", 0), word("bat", 1), word("mat", 1, 1)];

  it("finds the word with letters on either side in the same group, on the same line", () => {
    expect(rhymeNeighbour(tokens, 0, "after")).toBe(2);
    expect(rhymeNeighbour(tokens, 2, "before")).toBe(0);
    expect(rhymeNeighbour(tokens, 0, "before")).toBeNull();
    expect(rhymeNeighbour(tokens, 2, "after")).toBeNull(); // Another group
    expect(rhymeNeighbour(tokens, 3, "after")).toBeNull(); // Another line
    expect(rhymeNeighbour(tokens, 1, "after")).toBeNull(); // No letters
  });
});
