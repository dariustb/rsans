// The project, exactly as it's stored in a .rsans file and read by the engine.

// A piece of a word, for rhymes inside words: "stition" in "Superstition". A
// word's parts cover it from start to end, in order, and with any of them in a
// rhyme group they're highlighted in place of the whole word.
export interface RhymePart {
  from: number; // Its letters, from..to (not including to), counted in characters
  to: number;
  rhymeIndex: number | null;
  offsetMs: number; // When it's sung: this long after the word starts, up to its end
}

export interface Token {
  id: number;
  text: string;
  startMs: number;
  endMs: number;
  lineIndex: number;
  rhymeIndex: number | null;
  anchored?: boolean; // Its start was set by hand, so syncing other words never moves it
  endSet?: boolean; // Its end was set by hand, so it can stop short of the next word's start
  // Its highlight is joined to the word before's, over the space and any punctuation between
  // them, when that word ends highlighted in the group this one starts in (see rhymeJoinBefore)
  joinBefore?: boolean;
  parts?: RhymePart[]; // Its pieces, for rhymes inside it. Left out for a word highlighted whole.
}

export type LyricAlign = "left" | "center";

export interface ProjectFile {
  header: {
    fontName: string;
    fontPath: string;
    title: string;
    titleSize: number;
    artist: string;
    artistSize: number;
    media: string;
    // Where the cover ends and the lyrics begin, in video pixels. Left out for
    // the cover's own height when it fills the width.
    mediaHeight?: number;
    // How far the cover is moved up within that height when it's taller, in
    // video pixels. Left out for none.
    mediaOffset?: number;
    // The header box's color, #RRGGBB. Left out for DEFAULT_HEADER_BACKGROUND.
    background?: string;
    // The title's and artist's color, #RRGGBB. Left out for DEFAULT_TEXT_COLOR.
    textColor?: string;
    // The header box's width in video pixels, centered. Left out to fit the
    // title and artist with padding. Never narrower than the text.
    width?: number;
  };
  audio: { path: string; length: number | null };
  video: { width: number; height: number; background: string };
  // align: how the lines of lyrics sit across the video. Left out for left.
  // textColor: the lyrics' color, #RRGGBB. Left out for DEFAULT_TEXT_COLOR.
  // rubberband: whether lyrics that scroll rubberband back to the start at the
  // end of the video, so it loops seamlessly. Left out for on.
  layout: {
    fontName: string;
    fontPath: string;
    fontSize: number;
    lineHeight: number;
    align?: LyricAlign;
    textColor?: string;
    rubberband?: boolean;
  };
  model: { path: string };
  cmudict: string | null;
  colorSwatch: string[];
  tokens: Token[];
}

// The clay header box of projects that don't choose a color, as in the engine
export const DEFAULT_HEADER_BACKGROUND = "#D98B71";
// The title, artist and lyrics of projects that don't choose a color
export const DEFAULT_TEXT_COLOR = "#000000";
// A video background that isn't a color: the app's own dark mesh of pink and
// blue glows under a fine grain, drawn by the engine (rsans_export.cpp)
export const MESH_BACKGROUND = "mesh";

export interface ValidationError {
  field: string; // Dotted path matching the JSON keys, e.g. "audio.path"
  message: string;
}

export type EngineStep = "analyze" | "rhyme" | "export";

// The same starting values as the engine's defaultProject()
export function defaultProject(): ProjectFile {
  return {
    header: { fontName: "", fontPath: "", title: "", titleSize: 64, artist: "", artistSize: 36, media: "" },
    audio: { path: "", length: null },
    video: { width: 1080, height: 1920, background: "white" },
    layout: { fontName: "", fontPath: "", fontSize: 48, lineHeight: 60 },
    model: { path: "" },
    cmudict: null,
    colorSwatch: ["#FF8800", "#00AAFF", "#AA55FF", "#33CC66", "#FF3366", "#FFCC00"],
    tokens: [],
  };
}

const HEX_COLOR = /^#[0-9a-fA-F]{6}$/;

// Mirrors the engine's checks, with its messages, so the form can respond as
// you type. It can't tell whether files exist: `rsans-engine validate` replaces this
// once the engine is connected.
export const REQUIRED = "is required";

function checkRequired(errors: ValidationError[], field: string, value: string | null) {
  if (!value || value.trim() === "") {
    errors.push({ field, message: REQUIRED });
  }
}

// A font's name and file are chosen together, so they're one thing to fix
function checkFont(errors: ValidationError[], field: string, font: { fontName: string; fontPath: string }) {
  if (!font.fontName.trim() || !font.fontPath.trim()) {
    errors.push({ field: `${field}.fontName`, message: REQUIRED });
  }
}

function checkPositive(errors: ValidationError[], field: string, value: number) {
  if (!(value > 0)) {
    errors.push({ field, message: "must be greater than 0" });
  }
}

function checkEven(errors: ValidationError[], field: string, value: number) {
  if (value > 0 && value % 2 !== 0) {
    errors.push({ field, message: "must be an even number" });
  }
}

function checkAudio(p: ProjectFile, errors: ValidationError[]) {
  checkRequired(errors, "audio.path", p.audio.path);
}

function checkModel(p: ProjectFile, errors: ValidationError[]) {
  checkRequired(errors, "model.path", p.model.path);
}

function checkTokens(p: ProjectFile, errors: ValidationError[], required: boolean) {
  if (required && p.tokens.length === 0) {
    errors.push({ field: "tokens", message: "no lyrics yet; transcribe the song first" });
  }
  p.tokens.forEach((token, i) => {
    if (token.text.trim() === "") {
      errors.push({ field: `tokens[${i}].text`, message: "a word must not be empty" });
    }
  });
}

function checkVisuals(p: ProjectFile, errors: ValidationError[]) {
  checkRequired(errors, "header.title", p.header.title);
  checkPositive(errors, "header.titleSize", p.header.titleSize);
  checkRequired(errors, "header.artist", p.header.artist);
  checkPositive(errors, "header.artistSize", p.header.artistSize);
  checkFont(errors, "header", p.header);
  checkRequired(errors, "header.media", p.header.media);
  if (p.header.mediaHeight !== undefined) {
    if (p.header.mediaHeight < 0) {
      errors.push({ field: "header.mediaHeight", message: "must not be negative" });
    } else if (p.video.height > 0 && p.header.mediaHeight > p.video.height) {
      errors.push({ field: "header.mediaHeight", message: "must not be more than the video's height" });
    }
  }
  if (p.header.mediaOffset !== undefined && p.header.mediaOffset < 0) {
    errors.push({ field: "header.mediaOffset", message: "must not be negative" });
  }
  checkOptionalColor(errors, "header.background", p.header.background);
  checkOptionalColor(errors, "header.textColor", p.header.textColor);
  if (p.header.width !== undefined) {
    if (p.header.width < 0) {
      errors.push({ field: "header.width", message: "must not be negative" });
    } else if (p.video.width > 0 && p.header.width > p.video.width) {
      errors.push({ field: "header.width", message: "must not be more than the video's width" });
    }
  }
  checkPositive(errors, "video.width", p.video.width);
  checkEven(errors, "video.width", p.video.width);
  checkPositive(errors, "video.height", p.video.height);
  checkEven(errors, "video.height", p.video.height);
  checkRequired(errors, "video.background", p.video.background);
  checkFont(errors, "layout", p.layout);
  checkPositive(errors, "layout.fontSize", p.layout.fontSize);
  checkPositive(errors, "layout.lineHeight", p.layout.lineHeight);
  if (p.layout.align !== undefined && p.layout.align !== "left" && p.layout.align !== "center") {
    errors.push({ field: "layout.align", message: `must be left or center, got: ${p.layout.align}` });
  }
  checkOptionalColor(errors, "layout.textColor", p.layout.textColor);
}

// A color that can be left out, for its default
function checkOptionalColor(errors: ValidationError[], field: string, color: string | undefined) {
  if (color !== undefined && color !== "" && !HEX_COLOR.test(color)) {
    errors.push({ field, message: `must be a #RRGGBB color, got: ${color}` });
  }
}

function checkColors(p: ProjectFile, errors: ValidationError[]) {
  p.colorSwatch.forEach((color, i) => {
    if (!HEX_COLOR.test(color)) {
      errors.push({ field: `colorSwatch[${i}]`, message: `must be a #RRGGBB color, got: ${color}` });
    }
  });
  if (p.tokens.some(hasRhyme) && p.colorSwatch.length === 0) {
    errors.push({ field: "colorSwatch", message: "needs at least one color when words have rhyme groups" });
  }
}

export function validateForAnalyze(p: ProjectFile): ValidationError[] {
  const errors: ValidationError[] = [];
  checkAudio(p, errors);
  checkModel(p, errors);
  return errors;
}

export function validateForRhyme(p: ProjectFile): ValidationError[] {
  const errors: ValidationError[] = [];
  checkRequired(errors, "cmudict", p.cmudict);
  checkTokens(p, errors, true);
  return errors;
}

export function validateForExport(p: ProjectFile): ValidationError[] {
  const errors: ValidationError[] = [];
  checkVisuals(p, errors);
  checkAudio(p, errors);
  checkColors(p, errors);
  checkTokens(p, errors, true);
  return errors;
}

// A comma, which the engine joins to the word before it. It isn't highlighted
// with its rhyme group in the GUI.
export function isComma(token: Token): boolean {
  return token.text === ",";
}

// --- Rhymes inside words

// A word's characters, so accented letters and emoji count once, as in the engine
export function charsOf(text: string): string[] {
  return Array.from(text);
}

export function hasParts(token: Token): boolean {
  return (token.parts?.length ?? 0) > 0;
}

// Whether the word is highlighted at all, whole or in parts
export function hasRhyme(token: Token): boolean {
  return hasParts(token) ? token.parts!.some((part) => part.rhymeIndex !== null) : token.rhymeIndex !== null;
}

// The rhyme groups the word is in, whole or in parts, each once
export function rhymeGroupsOf(token: Token): number[] {
  const groups = hasParts(token) ? token.parts!.map((part) => part.rhymeIndex) : [token.rhymeIndex];
  return [...new Set(groups.filter((group): group is number => group !== null))];
}

// Numbers the rhyme groups 0, 1, 2... in the order they first come up in the
// lyrics (whole words and parts alike), so a group's color follows where it
// starts: a group that starts earlier than the others takes the first color,
// and the rest move down one. Changes the words in place; answers whether any
// group's number changed.
export function renumberRhymeGroups(tokens: Token[]): boolean {
  const order = new Map<number, number>();
  const renumber = (group: number | null): number | null => {
    if (group === null) {
      return null;
    }
    if (!order.has(group)) {
      order.set(group, order.size);
    }
    return order.get(group)!;
  };
  let changed = false;
  for (const token of tokens) {
    // A word in parts is drawn by its parts, so only theirs count
    if (hasParts(token)) {
      for (const part of token.parts!) {
        const group = renumber(part.rhymeIndex);
        if (group !== part.rhymeIndex) {
          part.rhymeIndex = group;
          changed = true;
        }
      }
    } else {
      const group = renumber(token.rhymeIndex);
      if (group !== token.rhymeIndex) {
        token.rhymeIndex = group;
        changed = true;
      }
    }
  }
  return changed;
}

export function partText(token: Token, part: RhymePart): string {
  return charsOf(token.text).slice(part.from, part.to).join("");
}

// When a part comes on: its offset into the word, no later than the word's end
export function partStartMs(token: Token, part: RhymePart): number {
  return token.startMs + Math.min(Math.max(part.offsetMs, 0), Math.max(token.endMs - token.startMs, 0));
}

// The marker between parts when they're typed: "Super|stition"
export const PART_MARKER = "|";

// The word with a marker between its parts, or just the word
export function markedParts(token: Token): string {
  if (!hasParts(token)) {
    return token.text;
  }
  return token.parts!.map((part) => partText(token, part)).join(PART_MARKER);
}

// The pieces of a word marked with "|", if they make up the word, in order,
// with no empty ones. Existing parts with the same letters keep their group
// and timing; new ones start where their letters fall within the word.
export function partsFromMarked(token: Token, marked: string): RhymePart[] | null {
  const pieces = marked.split(PART_MARKER);
  if (pieces.some((piece) => piece === "") || pieces.join("") !== token.text) {
    return null;
  }
  const length = charsOf(token.text).length;
  const duration = Math.max(token.endMs - token.startMs, 0);
  const parts: RhymePart[] = [];
  let from = 0;
  for (const piece of pieces) {
    const to = from + charsOf(piece).length;
    const kept = token.parts?.find((part) => part.from === from && part.to === to);
    parts.push(kept ? { ...kept } : { from, to, rhymeIndex: null, offsetMs: Math.round((duration * from) / length) });
    from = to;
  }
  return parts;
}

// How a word is drawn: its pieces, each with the group it's highlighted in (if
// any) and when that comes on. A word highlighted whole is one piece.
export interface WordPiece {
  text: string;
  group: number | null;
  startMs: number;
}

export function piecesOf(token: Token): WordPiece[] {
  if (!hasParts(token)) {
    return [{ text: token.text, group: token.rhymeIndex, startMs: token.startMs }];
  }
  return token.parts!.map((part) => ({ text: partText(token, part), group: part.rhymeIndex, startMs: partStartMs(token, part) }));
}

// Punctuation, spaces and symbols trimmed from a word's ends, as code point
// ranges. Anything else, accented letters, other scripts and emoji included, is
// part of the word. Kept the same as TRIMMED in the engine's rsans_data.cpp, so
// the preview highlights what the video does.
const TRIMMED: [number, number][] = [
  [0x00a0, 0x00a9], [0x00ab, 0x00b1], [0x00b4, 0x00b4], [0x00b6, 0x00b8], [0x00bb, 0x00bb], [0x00bf, 0x00bf],
  [0x00d7, 0x00d7], [0x00f7, 0x00f7], // Latin-1: ¡ « » ¿ ° × ÷, not ª º ² ³ ¹ µ ¼ ½ ¾
  [0x2000, 0x206f], // General Punctuation: – — ‘ ’ “ ” … ‽
  [0x2e00, 0x2e7f], // Supplemental Punctuation
  [0x3000, 0x3004], [0x3008, 0x3020], [0x3030, 0x3030], [0x303d, 0x303d], // CJK: 、 。 「 」
  [0xff01, 0xff0f], [0xff1a, 0xff20], [0xff3b, 0xff40], [0xff5b, 0xff65], // Fullwidth: ！ ， ？
];

function isTrimmed(char: string): boolean {
  const c = char.codePointAt(0) ?? 0;
  if (c < 0x80) {
    return !/[0-9A-Za-z]/.test(char);
  }
  return TRIMMED.some(([from, to]) => c >= from && c <= to);
}

// How a word is shown highlighted in the GUI: its pieces, with any quotes,
// commas and other punctuation at its start and end split off and left plain,
// so only its letters and digits are highlighted. Punctuation inside the word
// ("don't") stays. A word with no letters or digits, like a comma, isn't
// highlighted at all.
export function shownPiecesOf(token: Token): WordPiece[] {
  const chars = charsOf(token.text);
  const first = chars.findIndex((char) => !isTrimmed(char));
  const last = chars.findLastIndex((char) => !isTrimmed(char));
  const shown: WordPiece[] = [];
  let from = 0;
  for (const piece of piecesOf(token)) {
    const to = from + charsOf(piece.text).length;
    // Its letters within [first, last], or none when the word has none
    const start = first < 0 ? to : Math.min(Math.max(from, first), to);
    const end = first < 0 ? to : Math.max(Math.min(to, last + 1), start);
    const spans: [number, number, number | null][] = [
      [from, start, null],
      [start, end, piece.group],
      [end, to, null],
    ];
    for (const [a, b, group] of spans) {
      if (b <= a) {
        continue;
      }
      const text = chars.slice(a, b).join("");
      const previous = shown.at(-1);
      if (previous && previous.group === group && previous.startMs === piece.startMs) {
        previous.text += text;
      } else {
        shown.push({ text, group, startMs: piece.startMs });
      }
    }
    from = to;
  }
  return shown.length > 0 ? shown : [{ text: token.text, group: null, startMs: token.startMs }];
}

// The piece of a word, as shownPiecesOf, holding its first or last letter, if it has any
function letterPieceAt(token: Token, edge: "first" | "last"): { index: number; piece: WordPiece } | null {
  const chars = charsOf(token.text);
  const at = edge === "first" ? chars.findIndex((char) => !isTrimmed(char)) : chars.findLastIndex((char) => !isTrimmed(char));
  if (at < 0) {
    return null;
  }
  const pieces = shownPiecesOf(token);
  let from = 0;
  for (let index = 0; index < pieces.length; index++) {
    from += charsOf(pieces[index].text).length;
    if (at < from) {
      return { index, piece: pieces[index] };
    }
  }
  return null;
}

// Where a word's highlight can be joined to the one before it (with
// joinBefore): the word with letters before it on its line ends highlighted in
// the group the word starts in. That word, the pieces they meet at, and the
// group and when the join comes on: once both are on. As the engine's
// Ass::buildHighlights.
interface RhymeJoin {
  before: number;
  last: number;
  first: number;
  group: number;
  startMs: number;
}

function rhymeJoinBefore(tokens: Token[], index: number): RhymeJoin | null {
  const token = tokens[index];
  const first = token ? letterPieceAt(token, "first") : null;
  if (!first || first.piece.group === null) {
    return null;
  }
  for (let before = index - 1; before >= 0 && tokens[before].lineIndex === token.lineIndex; before--) {
    const last = letterPieceAt(tokens[before], "last");
    if (!last) {
      continue; // A comma: joined over
    }
    if (last.piece.group !== first.piece.group) {
      return null;
    }
    return { before, last: last.index, first: first.index, group: first.piece.group, startMs: Math.max(last.piece.startMs, first.piece.startMs) };
  }
  return null;
}

// The word the word's highlight could be joined to, before or after it, if any
export function rhymeNeighbour(tokens: Token[], index: number, side: "before" | "after"): number | null {
  if (side === "before") {
    return rhymeJoinBefore(tokens, index)?.before ?? null;
  }
  for (let after = index + 1; after < tokens.length && tokens[after].lineIndex === tokens[index].lineIndex; after++) {
    if (letterPieceAt(tokens[after], "first")) {
      return rhymeJoinBefore(tokens, after)?.before === index ? after : null;
    }
  }
  return null;
}

// How a line of words is shown highlighted: each word's pieces, as
// shownPiecesOf, and how the space before it is highlighted, if at all. A word
// joined to the one before it (see rhymeJoinBefore) has the punctuation,
// spaces and letterless words (a comma) between them highlighted too.
export interface ShownWord {
  pieces: WordPiece[];
  gapBefore: { group: number; startMs: number } | null;
}

export function shownLineOf(tokens: Token[]): ShownWord[] {
  const words: ShownWord[] = tokens.map((token) => ({ pieces: shownPiecesOf(token), gapBefore: null }));
  tokens.forEach((token, i) => {
    const join = token.joinBefore ? rhymeJoinBefore(tokens, i) : null;
    if (!join) {
      return;
    }
    const fill = { group: join.group, startMs: join.startMs };
    const paint = (piece: WordPiece) => Object.assign(piece, fill);
    words[join.before].pieces.slice(join.last + 1).forEach(paint);
    for (let between = join.before + 1; between < i; between++) {
      words[between].pieces.forEach(paint);
      words[between].gapBefore = { ...fill };
    }
    words[i].pieces.slice(0, join.first).forEach(paint);
    words[i].gapBefore = { ...fill };
  });
  return words;
}

// A rhyme group's color. Groups wrap around the swatch, as they do in the video.
export function groupColor(swatch: string[], group: number): string {
  return swatch.length > 0 ? swatch[group % swatch.length] : "#888888";
}

// Black or white, whichever reads better on a #RRGGBB background
export function textOn(hex: string): string {
  const value = parseInt(hex.slice(1), 16);
  const luminance = 0.299 * (value >> 16) + 0.587 * ((value >> 8) & 255) + 0.114 * (value & 255);
  return luminance > 140 ? "#000000" : "#ffffff";
}

export function formatTime(ms: number, precise = false): string {
  const clamped = Math.max(0, ms);
  const minutes = Math.floor(clamped / 60000);
  const seconds = Math.floor(clamped / 1000) % 60;
  const base = `${minutes}:${String(seconds).padStart(2, "0")}`;
  return precise ? `${base}.${String(Math.floor(clamped % 1000)).padStart(3, "0")}` : base;
}
