<script lang="ts">
  import ChecksList from "#lib/components/ChecksList.svelte";
  import Icon from "#lib/components/Icon.svelte";
  import { PART_MARKER, formatTime, groupColor, hasParts, markedParts, partStartMs, partText, partsFromMarked, rhymeNeighbour, textOn } from "#lib/project.ts";
  import { ws, type LineMove } from "#lib/workspace.svelte.ts";

  import { tick } from "svelte";

  let { textInput = $bindable() }: { textInput?: HTMLInputElement } = $props();

  const NUDGE_MS = 50;
  const token = $derived(ws.tokens[ws.selectedWord]);

  // keys: the shortcut for each direction on the lyrics sheet, if there is one
  const NUDGES = [
    { id: "start", label: "Start", keys: ["[", "]"] },
    { id: "end", label: "End", keys: ["Shift+[", "Shift+]"] },
    { id: "move", label: "Move", keys: null },
  ] as const;

  function timeOf(id: "start" | "end" | "move"): string {
    if (!token) {
      return "";
    }
    if (id === "start") {
      return formatTime(token.startMs, true);
    }
    if (id === "end") {
      return formatTime(token.endMs, true);
    }
    return `${token.endMs - token.startMs} ms`;
  }

  const LINE_MOVES: { move: LineMove; label: string; keys: string }[] = [
    { move: "up", label: "Move up", keys: "Alt+Up" },
    { move: "down", label: "Move down", keys: "Alt+Down" },
    { move: "new-above", label: "New line above", keys: "Alt+Shift+Up" },
    { move: "new-below", label: "New line below", keys: "Alt+Shift+Down" },
  ];

  // Says which words go with it, since the lyrics stay in order
  function lineMoveTitle(move: LineMove, keys: string): string {
    const others = ws.wordsMovedWith(ws.selectedWord, move);
    const side = move === "up" || move === "new-above" ? "before" : "after";
    const along = others === 0 ? "" : ` The ${others === 1 ? "word" : `${others} words`} ${side} it on this line go${others === 1 ? "es" : ""} too.`;
    return `${keys}.${along}`;
  }

  // What's in a group, for its label: whole words, or the parts of words in it
  function wordsOf(names: string[]): string {
    return names.length > 4 ? `${names.slice(0, 4).join(", ")} +${names.length - 4}` : names.join(", ");
  }

  // The neighbouring words in the same group it can share a highlight with
  const neighbours = $derived(
    token
      ? (["before", "after"] as const).flatMap((side) => {
          const index = rhymeNeighbour(ws.tokens, ws.selectedWord, side);
          if (index === null) {
            return [];
          }
          const joiner = side === "before" ? ws.selectedWord : index; // The later word holds the join
          return [{ side, text: ws.tokens[index].text, joiner, joined: ws.tokens[joiner].joinBefore ?? false }];
        })
      : [],
  );

  // The parts being typed, "Super|stition". Starts as the word's parts and is
  // put back when the word or its parts change.
  let partsDraft = $derived(token ? markedParts(token) : "");
  const partsDraftValid = $derived(!token || partsFromMarked(token, partsDraft) !== null);

  function applyPartsDraft() {
    if (token && !ws.setWordParts(ws.selectedWord, partsDraft)) {
      return;
    }
    partsDraft = token ? markedParts(token) : "";
  }

  function choosePartGroup(part: number, value: string) {
    ws.setPartRhyme(ws.selectedWord, part, value === "" ? null : value === "new" ? ws.newRhymeGroup() : Number(value));
  }

  async function editNewWord(after: boolean) {
    if (ws.addWord(after) !== null) {
      textInput?.focus();
      await tick();
      textInput?.select();
    }
  }
</script>

{#snippet wordCard()}
  {#if token}
    <div class="flex flex-col gap-3">
      <div>
        <label for="word-text" class="mb-1 block text-dim">Word</label>
        <input
          id="word-text"
          bind:this={textInput}
          class="input"
          value={token.text}
          disabled={ws.running}
          aria-invalid={token.text.trim() === ""}
          spellcheck="false"
          oninput={(event) => ws.setWordText(ws.selectedWord, event.currentTarget.value)}
          onblur={(event) => {
            const trimmed = event.currentTarget.value.trim();
            if (trimmed && trimmed !== token?.text) {
              ws.setWordText(ws.selectedWord, trimmed);
            }
          }}
          onkeydown={(event) => {
            if (event.key === "Enter" || event.key === "Escape") {
              document.querySelector<HTMLElement>(`[data-word="${ws.selectedWord}"]`)?.focus();
            }
          }}
        />
        {#if token.text.trim() === ""}
          <p class="mt-1 text-[0.8846rem] text-bad">A word must not be empty. Delete it if it was never sung.</p>
        {:else if hasParts(token)}
          <p class="mt-1 text-[0.8846rem] text-faint">Changing the word removes its parts and their highlights.</p>
        {/if}
      </div>
    </div>
  {/if}
{/snippet}

<aside aria-label="Inspector" class="flex h-full flex-col border-l border-line bg-panel">
  <div class="flex h-8 shrink-0 items-center border-b border-line px-3">
    <h2 class="panel-title">
      {#if !ws.project}Inspector{:else if ws.step === "project" || ws.step === "transcribe" || ws.step === "export"}Checks{:else if ws.step === "lyrics"}Word{:else}Rhyme group{/if}
    </h2>
  </div>

  <div class="min-h-0 flex-1 overflow-y-auto p-3">
    {#if !ws.project}
      <p class="text-faint">Open a project to see its details here.</p>
    {:else if ws.step === "project"}
      <div class="flex flex-col gap-4">
        <ChecksList title="Transcribe" errors={ws.analyzeErrors} />
        <ChecksList title="Detect rhymes" errors={ws.rhymeErrors.filter((e) => e.field !== "tokens")} />
        <ChecksList title="Export" errors={ws.exportErrors.filter((e) => e.field !== "tokens")} />
      </div>
    {:else if ws.step === "transcribe"}
      <ChecksList title="Transcribe" errors={ws.analyzeErrors} />
    {:else if ws.step === "export"}
      <ChecksList title="Export video" errors={ws.exportErrors} />
    {:else if !token}
      <p class="text-faint">No words yet.</p>
    {:else if ws.step === "lyrics"}
      <div class="flex flex-col gap-4">
        {@render wordCard()}

        <div>
          <div class="mb-1 flex items-center gap-2">
            <h3 class="text-dim">Timing</h3>
            {#if token.anchored}
              <span class="flex items-center gap-1 text-[0.8846rem] text-focus">
                <span class="size-1.5 rounded-full bg-focus"></span>
                Set by hand
              </span>
              <button
                class="ml-auto text-[0.8846rem] text-dim enabled:hover:text-fg"
                disabled={ws.running}
                title="Let syncing other words move this one again"
                onclick={() => ws.clearAnchor(ws.selectedWord)}
              >
                Clear
              </button>
            {/if}
          </div>
          {#each NUDGES as nudge (nudge.id)}
            <div class="flex items-center justify-between py-0.5">
              <span class="w-12">{nudge.label}</span>
              <span class="tabular flex-1 text-[0.9231rem] text-dim">{timeOf(nudge.id)}</span>
              <div class="flex gap-1">
                <button class="btn btn-icon h-6! w-6!" disabled={ws.running} aria-label="{nudge.label} 50 milliseconds earlier" title={nudge.keys ? `${nudge.keys[0]} (Alt for 10 ms)` : undefined} onclick={() => ws.nudgeWord(ws.selectedWord, nudge.id, -NUDGE_MS)}>
                  <Icon name="minus" size={12} />
                </button>
                <button class="btn btn-icon h-6! w-6!" disabled={ws.running} aria-label="{nudge.label} 50 milliseconds later" title={nudge.keys ? `${nudge.keys[1]} (Alt for 10 ms)` : undefined} onclick={() => ws.nudgeWord(ws.selectedWord, nudge.id, NUDGE_MS)}>
                  <Icon name="plus" size={12} />
                </button>
              </div>
            </div>
          {/each}
          <button class="btn mt-1.5 w-full" onclick={() => ws.playFromWordOrPause()}>
            <Icon name={ws.playback === "playing" ? "pause" : "play"} size={12} />
            {ws.playback === "playing" ? "Pause" : "Listen from here"}
          </button>
          <button
            class="btn mt-1.5 w-full"
            disabled={ws.running}
            title="S. Pins the word there; the words between it and other pinned words are stretched to fit."
            onclick={() => ws.setWordStartAtPlayhead()}
          >
            Set start at playhead ({formatTime(ws.playheadMs, true)})
          </button>
        </div>

        <div>
          <h3 class="mb-1 text-dim">Words on this line</h3>
          <div class="grid grid-cols-2 gap-1.5">
            <button class="btn" disabled={ws.running} onclick={() => editNewWord(false)}>Add before</button>
            <button class="btn" disabled={ws.running} onclick={() => editNewWord(true)}>Add after</button>
          </div>
          <button class="btn mt-1.5 w-full" disabled={ws.running} onclick={() => ws.deleteWord(ws.selectedWord)}>Delete word</button>
        </div>

        <div>
          <h3 class="mb-1 text-dim">Line</h3>
          <div class="grid grid-cols-2 gap-1.5">
            {#each LINE_MOVES as { move, label, keys } (move)}
              <button
                class="btn"
                disabled={!ws.canMoveWordLine(ws.selectedWord, move)}
                title={lineMoveTitle(move, keys)}
                onclick={() => ws.moveWordLine(ws.selectedWord, move)}
              >
                {label}
              </button>
            {/each}
          </div>
          <p class="mt-1.5 text-[0.8846rem] text-faint">The lyrics stay in order, so words between it and the line break move with it.</p>
        </div>
      </div>
    {:else}
      <div class="flex flex-col gap-4">
        {@render wordCard()}

        <fieldset disabled={ws.running}>
          <legend class="mb-1 text-dim">Group for this word</legend>
          {#if hasParts(token)}
            <p class="mb-1 text-[0.8846rem] text-faint">It's in parts, below. Choosing a group here highlights the whole word instead.</p>
          {/if}
          <div class="flex flex-col gap-0.5">
            <button
              class="flex min-h-7 items-center gap-2 rounded px-1.5 text-left enabled:hover:bg-hover {token.rhymeIndex === null && !hasParts(token) ? 'bg-raised font-semibold' : ''}"
              aria-pressed={token.rhymeIndex === null && !hasParts(token)}
              onclick={() => ws.setWordRhyme(ws.selectedWord, null)}
            >
              <span class="size-3.5 shrink-0 rounded-sm border border-line-strong"></span>
              None
            </button>
            {#each ws.groups as { group, names } (group)}
              {@const color = groupColor(ws.project.colorSwatch, group)}
              {@const chosen = token.rhymeIndex === group && !hasParts(token)}
              <button
                class="flex min-h-7 items-center gap-2 rounded px-1.5 py-1 text-left enabled:hover:bg-hover {chosen ? 'bg-raised' : ''}"
                aria-pressed={chosen}
                onclick={() => ws.setWordRhyme(ws.selectedWord, group)}
              >
                <span class="flex size-3.5 shrink-0 items-center justify-center rounded-sm" style:background={color} style:color={textOn(color)}>
                  {#if chosen}<Icon name="check" size={10} />{/if}
                </span>
                <span class="min-w-0 text-[0.9231rem] leading-tight {chosen ? 'text-fg' : 'text-dim'}">{wordsOf(names)}</span>
              </button>
            {/each}
            <button class="flex min-h-7 items-center gap-2 rounded px-1.5 text-left enabled:hover:bg-hover" onclick={() => ws.setWordRhyme(ws.selectedWord, ws.newRhymeGroup())}>
              <span class="flex size-3.5 shrink-0 items-center justify-center text-dim"><Icon name="plus" size={12} /></span>
              New group
            </button>
          </div>
          {#if neighbours.length > 0}
            <div class="mt-2 flex flex-col gap-1">
              {#each neighbours as { side, text, joiner, joined } (side)}
                <label class="flex items-center gap-1.5" title="One highlight over both words, with the space and any punctuation between them">
                  <input type="checkbox" class="accent-accent" checked={joined} onchange={(event) => ws.setJoinBefore(joiner, event.currentTarget.checked)} />
                  Join with “{text}” {side === "before" ? "before it" : "after it"}
                </label>
              {/each}
            </div>
          {/if}
        </fieldset>

        <fieldset disabled={ws.running}>
          <legend class="mb-1 text-dim">Rhymes inside the word</legend>
          <label for="word-parts" class="sr-only">Parts of the word</label>
          <input
            id="word-parts"
            class="input font-mono"
            bind:value={partsDraft}
            placeholder="Super{PART_MARKER}stition"
            spellcheck="false"
            aria-invalid={!partsDraftValid}
            aria-describedby="word-parts-hint"
            onblur={applyPartsDraft}
            onkeydown={(event) => {
              if (event.key === "Enter") {
                applyPartsDraft();
              } else if (event.key === "Escape") {
                partsDraft = markedParts(token);
              }
            }}
          />
          <p id="word-parts-hint" class="mt-1 text-[0.8846rem] {partsDraftValid ? 'text-faint' : 'text-bad'}">
            {#if partsDraftValid}
              Type {PART_MARKER} between the parts, then press Enter. Each part can rhyme on its own.
            {:else}
              Use the word's letters, in order, with {PART_MARKER} between parts.
            {/if}
          </p>

          {#if hasParts(token)}
            <div class="mt-2 flex flex-col gap-2">
              {#each token.parts ?? [] as part, p (p)}
                {@const color = part.rhymeIndex !== null ? groupColor(ws.project.colorSwatch, part.rhymeIndex) : null}
                <div class="rounded border border-line p-1.5">
                  <div class="flex items-center gap-2">
                    <span
                      class="min-w-0 truncate rounded-[3px] px-1.5 font-semibold"
                      style:background={color ?? "var(--color-raised)"}
                      style:color={color ? textOn(color) : undefined}>{partText(token, part)}</span
                    >
                    <select
                      class="input ml-auto h-7! w-36! shrink-0 text-[0.9231rem]"
                      aria-label="Rhyme group for {partText(token, part)}"
                      value={part.rhymeIndex === null ? "" : String(part.rhymeIndex)}
                      onchange={(event) => choosePartGroup(p, event.currentTarget.value)}
                    >
                      <option value="">None</option>
                      {#each ws.groups as { group, names } (group)}
                        <option value={String(group)}>{wordsOf(names)}</option>
                      {/each}
                      <option value="new">New group</option>
                    </select>
                  </div>
                  {#if part.rhymeIndex !== null}
                    <div class="mt-1 flex items-center gap-1">
                      <span class="text-[0.8846rem] text-dim">Comes on</span>
                      <span class="tabular flex-1 text-[0.9231rem] text-dim">{formatTime(partStartMs(token, part), true)}</span>
                      <button class="btn btn-icon h-6! w-6!" aria-label="{partText(token, part)} comes on 50 milliseconds earlier" onclick={() => ws.nudgePart(ws.selectedWord, p, -NUDGE_MS)}>
                        <Icon name="minus" size={12} />
                      </button>
                      <button class="btn btn-icon h-6! w-6!" aria-label="{partText(token, part)} comes on 50 milliseconds later" onclick={() => ws.nudgePart(ws.selectedWord, p, NUDGE_MS)}>
                        <Icon name="plus" size={12} />
                      </button>
                      <button
                        class="btn h-6! px-1.5! text-[0.8846rem]"
                        title="Comes on at the playhead ({formatTime(ws.playheadMs, true)}), within the word"
                        onclick={() => ws.setPartStartAtPlayhead(ws.selectedWord, p)}
                      >
                        At playhead
                      </button>
                    </div>
                  {/if}
                </div>
              {/each}
              <button class="btn w-full" onclick={() => ws.setWordParts(ws.selectedWord, token.text)}>Join the parts</button>
            </div>
          {/if}
        </fieldset>
      </div>
    {/if}
  </div>
</aside>
