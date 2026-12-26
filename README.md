# stremio-webos

My fork of [Stremio Origin](https://github.com/stremio-origin/webos), a native Stremio client for LG TVs. See the original for the full feature list.

## Changes

**Player**
- Back hides the controls first, then exits.

**Streams**
- Right on a stream lists its subtitle formats and languages (ASS, SRT, PGS...).

**Skip intro / recap / next episode**
- No countdowns. They stay until OK or Back.
- Back dismisses them one at a time.
- If the next episode card was dismissed, it comes back once at the end (needs Auto-play next episode).
- Adjustable transparency: solid, light, medium, clear.
- Mini next episode card, no thumbnail.

The last two are in Settings > Player Studio.

## Install

Download the `.ipk` from [Releases](https://github.com/Weiming95/stremio-webos/releases) and install it with [webOS Dev Manager](https://github.com/webosbrew/dev-manager-desktop). The TV has to be in Developer Mode.

To build it yourself: `tools/package.sh` (needs the webOS SDK). Torrents need `tools/build-engine.sh webos` first, DTS audio needs `tools/build-ffmpeg.sh webos`.

No Trakt or TMDB keys are included. Add your own in Settings > Keys.

Only tested on an LG G4. New settings are in English only.

## Credits

[Stremio Origin](https://github.com/stremio-origin/webos) did all the hard work. It uses [Nuvio Engine](https://github.com/NuvioMedia/nuvio-engine) (GPL-3.0, modified), [liquid-glass-react](https://github.com/rdev/liquid-glass-react) (modified), [Twemoji](https://github.com/jdecked/twemoji) (CC-BY 4.0) and [Kenney's interface sounds](https://kenney.nl/assets/interface-sounds) (CC0). The rest is in [third_party/licenses](third_party/licenses/README.txt).

Not affiliated with Stremio or LG.

GPL-3.0, see [LICENSE](LICENSE).
