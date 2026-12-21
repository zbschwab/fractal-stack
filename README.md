# fractal-stack

GPU-accelerated fractal art generator. Renders several fractal-flame layers in CUDA, then colorizes and stacks them into a single PNG.

Final project for CSC-213 (Grinnell College) with Abby Ressner, inspired by [flam3](https://github.com/scottdraves/flam3/blob/master/flam3.c) and Bradlee Speice's tonemapping [blogpost](https://speice.io/2024/11/playing-with-fire-log-density/).

<table align="center">
  <tr>
    <td align="center"><img src="images/demo1.png" width="400"><br><sub>3 layers (demo1.png)</sub></td>
    <td align="center"><img src="images/demo2.png" width="400"><br><sub>1 layer, (demo2.png)</sub></td>
  </tr>
</table>

## How it works

1. **Render:** (in `compute.cu`) each layer is an iterated function system (up to 5 weighted affine transforms, each with a variation: linear, sinusoidal, spherical, or swirl). A CUDA kernel runs 65,536 parallel orbits and accumulates hits into a 2048×2048 density map (`.dmap`).
2. **Colorize:** (in `colorize.c`) each layer gets a gradient between two colors, then the layers are composited over a background color.

## Build

Requires an NVIDIA GPU, `nvcc`, and `libpng`.

```
make
```

## Use

```
./fractal-stack config [<config.txt>]
./fractal-stack eq-defs
./fractal-stack <out.png> <color-config.txt> -r <N>
./fractal-stack <out.png> <color-config.txt> -w <dmap-stem> <N> <render-config-1.txt> ... <render-config-N.txt>
```

- `config`: open the menu to make new color and render configs (or edit `<config.txt>`), then get the `-w` command to render them
- `eq-defs`: print the equation definitions
- `-w`: render `<N>` layers (1-5) to `<dmap-stem>-1.dmap` ... `<dmap-stem>-<N>.dmap`, then colorize
- `-r`: load `<N>` previously rendered dmaps and colorize

The dmap filenames must match those in `<color-config.txt>`. Configs live in `color-configs/` and `render-configs/`; output goes to `images/`.

Configs live in `color-configs/` and `render-configs/`; output goes to `images/`. Run `./fractal-stack` with no arguments for full usage.

Full demos can be run with
```
./fractal-stack demo1.png demo1.txt -w demo1 3 demo1-1.txt demo1-2.txt demo1-3.txt   
./fractal-stack demo1.png demo1.txt -r 3
```
```
./fractal-stack demo2.png demo2.txt -w demo2 1 demo1-1.txt
./fractal-stack demo2.png demo2.txt -r 1
```

## License

MIT