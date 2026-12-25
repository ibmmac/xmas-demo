# XMAS 64

A Christmas demo for Linux in the spirit of the Commodore 64 scene, with modern 3D rendering.
About 3:40 long, looping; order and lengths can be changed in `xmas.conf`. All graphics, the font and the synth music are generated in code.

![Manger scene: a lantern-lit stable under the Star of Bethlehem](docs/manger.png)

## Build and run

    sudo apt install gcc make pkg-config libsdl2-dev
    make
    ./xmas            # or ./xmas --fullscreen

Internet radio is optional and needs two more packages:

    sudo apt install libcurl4-openssl-dev libmpg123-dev
    make clean all

Needs OpenGL 3.3.

## Keys

| Key | Action |
|---|---|
| Space | pause |
| Left / Right | previous / next scene |
| M | switch between the synth and internet radio |
| + / - | volume |
| F | fullscreen |
| Esc | quit |

## Scenes

| | |
|---|---|
| ![C64-style boot screen with loader stripes](docs/boot.png) | ![Christmas tree under the northern lights](docs/tree.png) |
| ![Snowy village with a sleigh crossing the moon](docs/village.png) | ![Reflective baubles in front of raster bars](docs/ornaments.png) |
| ![Candy-cane tunnel](docs/tunnel.png) | ![Finale with fireworks and a Merry Christmas greeting](docs/finale.png) |

Boot screen, Christmas tree, village, ornaments with raster bars, candy-cane tunnel, manger, finale.
Scene lengths come from the music (Jingle Bells, Deck the Halls, We Wish You a Merry Christmas,
Silent Night; all public domain), and the lights follow the synth voices.

## Settings

Edit `xmas.conf`, next to the program, and restart the demo:

    tree    = auto    # as long as its tune
    village = 60      # 60 seconds (5 to 3600)
    tunnel  = off     # not shown
    tunnel speed = 0.5         # 1 is the original speed (0.1 to 3)
    tree message = HELLO FROM ALL OF US <3
    radio   = http://listen.181fm.com/181-xmix_128k.mp3

Screens run in the order they are listed, and one may be listed more than once. Tunes repeat in
long scenes and fade out in short ones. Each screen except boot has a scrolling message; leave it
empty for none, and write `<3` for a heart. `--config FILE` uses another file.

## Radio

M plays the station set in `xmas.conf`, by default 181.FM Christmas Mix. `--radio URL` overrides it.
Links can be an MP3 stream, `.pls` or `.m3u`.
If the stream fails, the demo returns to the synth. Track titles appear in the scroller.

## Slow graphics cards

The 3D resolution drops automatically when frames take too long, then shadows are switched off.
Text always stays sharp. To choose yourself: `--scale 0.5 --msaa 0 --no-shadows`.
`./xmas --bench` prints frame times per scene.

## Other options

`./xmas --help` lists everything, including `--shot T file.bmp` (a still) and `--wav file.wav N` (the music).

## Source

`timeline.c` running order and scroll texts, `scenes.c` scenes, `songs.c` tunes, `synth.c` sound,
`gfx.c` renderer, `mesh.c` shapes, `text.c` font and overlays, `audio.c` / `radio.c` playback,
`config.c` settings.
`make debug` builds with the address and undefined-behaviour sanitizers.

## License

MIT, see [LICENSE](LICENSE).
