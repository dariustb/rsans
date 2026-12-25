<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
  import { invoke, isTauri } from "@tauri-apps/api/core";
  import Dialog from "./Dialog.svelte";
  import Icon from "./Icon.svelte";

  const COFFEE = "https://buymeacoffee.com/sleepy";
  const REPO = "https://github.com/dariustb/rsans";

  // In the app, links open in the browser rather than in the app's own window
  function openLink(event: MouseEvent, url: string) {
    if (!isTauri()) {
      return; // The browser preview opens it as a normal link
    }
    event.preventDefault();
    invoke("open_link", { url }).catch((error) => ws.notify(String(error)));
  }

  // What RSANS is built on, with each one's license
  const CREDITS = [
    ["FFmpeg", "LGPL/GPL"],
    ["whisper.cpp", "MIT"],
    ["CMU Pronouncing Dictionary", "FreeBSD"],
    ["Tauri", "MIT/Apache-2.0"],
    ["Svelte and SvelteKit", "MIT"],
    ["Tailwind CSS", "MIT"],
    ["CLI11", "New BSD"],
    ["nlohmann/json", "MIT"],
    ["libsndfile", "LGPL-2.1"],
    ["libass", "ISC"],
    ["dr_libs", "MIT"],
    ["stb", "MIT"],
  ];

  const version = isTauri() ? invoke<string>("app_version") : Promise.resolve("");
</script>

<Dialog title="About RSANS" onclose={() => (ws.dialog = null)}>
  <div class="flex flex-col items-center py-3 text-center">
    <img src="/favicon.png" alt="" class="mb-2 size-16" />
    <p class="text-[2rem] font-bold leading-none tracking-[0.12em]">RSANS</p>
    {#await version then value}
      {#if value}<p class="tabular mt-2 text-dim">Version {value}</p>{/if}
    {/await}
    <p class="mt-4">Lyric annotation editor and visualizer.</p>
    <!-- The copyright, with the link to the repository beside it -->
    <div class="mt-3 flex items-center gap-1 text-faint">
      <p>© 2026 Darius Brown · MPL 2.0</p>
      <a
        href={REPO}
        target="_blank"
        rel="noreferrer"
        class="btn btn-icon h-7! w-7! border-transparent bg-transparent text-faint hover:text-fg"
        aria-label="RSANS on GitHub"
        title="RSANS on GitHub"
        onclick={(event) => openLink(event, REPO)}
      >
        <Icon name="github" size={18} />
      </a>
    </div>
    <a
      href={COFFEE}
      target="_blank"
      rel="noreferrer"
      class="btn btn-mesh mt-4"
      title={COFFEE}
      onclick={(event) => openLink(event, COFFEE)}
    >
      <Icon name="coffee" size={15} />
      Buy me a coffee
    </a>
  </div>

  <details class="mt-2 border-t border-line pt-2">
    <summary class="cursor-default select-none text-dim">Acknowledgements</summary>
    <ul class="mt-2">
      {#each CREDITS as [name, license] (name)}
        <li class="flex justify-between gap-3 py-0.5">
          <span>{name}</span>
          <span class="text-faint">{license}</span>
        </li>
      {/each}
    </ul>
  </details>
</Dialog>
