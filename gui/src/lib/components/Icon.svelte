<script lang="ts">
  const PATHS = {
    play: "M5 3.5v9l8-4.5z",
    pause: "M4.5 3h2.6v10H4.5zM8.9 3h2.6v10H8.9z",
    stop: "M4 4h8v8H4z",
    check: "M3.2 8.4 6.4 11.6 12.8 4.6",
    alert: "M8 3v6M8 11.6v1.2",
    chevron: "M6 3.5 10.5 8 6 12.5",
    arrow: "M3 8h9M8.5 4.5 12 8l-3.5 3.5",
    plus: "M8 3.5v9M3.5 8h9",
    minus: "M3.5 8h9",
    close: "M4 4l8 8M12 4l-8 8",
    "align-left": "M2.5 4h11M2.5 8h7M2.5 12h9",
    "align-center": "M2.5 4h11M4.5 8h7M3.5 12h9",
    // GitHub's mark, from its Octicons (MIT)
    github: "M8 0c4.42 0 8 3.58 8 8a8.013 8.013 0 0 1-5.45 7.59c-.4.08-.55-.17-.55-.38 0-.27.01-1.13.01-2.2 0-.75-.25-1.23-.54-1.48 1.78-.2 3.65-.88 3.65-3.95 0-.88-.31-1.59-.82-2.15.08-.2.36-1.02-.08-2.12 0 0-.67-.22-2.2.82-.64-.18-1.32-.27-2-.27-.68 0-1.36.09-2 .27-1.53-1.03-2.2-.82-2.2-.82-.44 1.1-.16 1.92-.08 2.12-.51.56-.82 1.28-.82 2.15 0 3.06 1.86 3.75 3.64 3.95-.23.2-.44.55-.51 1.07-.46.21-1.61.55-2.33-.66-.15-.24-.6-.83-1.23-.82-.67.01-.27.38.01.53.34.19.73.9.82 1.13.16.45.68 1.31 2.69.94 0 .67.01 1.3.01 1.49 0 .21-.15.45-.55.38A7.995 7.995 0 0 1 0 8c0-4.42 3.58-8 8-8Z",
    coffee: "M3 6.5h8v3a3.5 3.5 0 0 1-3.5 3.5h-1A3.5 3.5 0 0 1 3 9.5zM11 7.5h.75a1.75 1.75 0 0 1 0 3.5H10.6M5.5 2.5v1.5M8.5 2.5v1.5",
  } as const;

  // Sizes are in pixels at the app's original 13px text, and scale with the text
  let { name, size = 14 }: { name: keyof typeof PATHS; size?: number } = $props();
  const length = $derived(`${size / 13}rem`);
  const filled = $derived(name === "play" || name === "pause" || name === "stop" || name === "github");
</script>

<svg
  style:width={length}
  style:height={length}
  viewBox="0 0 16 16"
  aria-hidden="true"
  fill={filled ? "currentColor" : "none"}
  stroke={filled ? "none" : "currentColor"}
  stroke-width="1.7"
  stroke-linecap="round"
  stroke-linejoin="round"
>
  <path d={PATHS[name]} />
</svg>
