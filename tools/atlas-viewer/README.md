# Atlas Viewer

A single-file, no-build HTML tool for browsing sprite atlases in the Starling/Sparrow
`<TextureAtlas><SubTexture name x y width height/>` format (the format Kenney sprite sheets use).
Use it to find a sprite's name and rect without opening an image editor.

## Usage

Open `index.html` in Chrome or Edge, then either:

- **Open folder…**: pick the repo root to list every atlas `.xml` that has a matching `.png`
  (skips `.git`, `build`, `out`, `.vs`), or
- **Load files…**: pick (or drag in) one atlas's `.xml` and `.png` together.

**Sheet** view shows the whole atlas with each sprite outlined; hover for its name, size and position.
**Table** view lists sprites with a preview, size and a **copy** button for the name.
The filter box narrows both views by name.

## Screenshots

**Sheet**

![Sheet view](screenshots/sheet.webp)

**Table**, filtered to `playership1`

![Table view](screenshots/table.png)
