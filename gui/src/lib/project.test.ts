import { describe, expect, it } from "vitest";
import { defaultProject, shownPiecesOf, validateForExport, type ProjectFile, type Token } from "./project";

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
