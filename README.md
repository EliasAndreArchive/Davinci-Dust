# LightBlack Dust Shuffle

A Windows x64 OpenFX effect for DaVinci Resolve. Shuffle 132 film textures with seeded quarter turns, category weights, color or luma, inversion, and gain. Fine Dust Cleanup fades isolated specks while favoring longer scratches and broader marks. The companion HTML preview has an A/B split and diagnostic layers for source texture, raw marks, targeted dust, protected marks, and cleaned marks.

## Example

![Film-textured still of sunlit trees with visible brush streaks](docs/lightblack-dust-shuffle-example.png)

### Animated example

![Looping example of film-textured footage looking up through sunlit trees](docs/lightblack-dust-shuffle-animation.gif)

## Resolve Inspector

Use Category Weights to set how often each texture appears. Fine Dust Cleanup fades small specks, and Gain and Mix control how visible the marks are.

![LightBlack Dust Shuffle controls in the Resolve Inspector, including category weights, Fine Dust Cleanup, texture color, and shuffle settings](docs/lightblack-dust-shuffle-settings.png)

## Install

1. Download the Windows ZIP from [Releases](https://github.com/EliasAndreArchive/Davinci-Dust/releases) and extract it.
2. Get LightBlack008.mov from the Dirty Film FX folder in the [free CinePacks Film FX sample](https://cinepacks.store/products/free-film-fx). Install FFmpeg and Python 3 and make both available on PATH. The optional HTML preview also requires NumPy.
3. In PowerShell, run the following from the extracted release folder. Add -Preview to generate the standalone HTML as well.

   ~~~powershell
   .\Build-Textures.ps1 -Clip 'C:\path\to\LightBlack008.mov'
   ~~~

4. Quit Resolve. Copy the complete LightBlackDustShuffle.ofx.bundle directory into C:\Program Files\Common Files\OFX\Plugins. Restart Resolve and look for **LightBlack Dust Shuffle** under **Effects Library → Open FX**.
5. In **Inspector → Effects**, start with **Fine Dust Cleanup** at 0.65. Category weights set how often each type appears. Zero excludes a category. Gain and Mix set the strength of the marks.

## Build from source

Install Visual Studio Build Tools with the C++ desktop workload and Blackmagic’s OpenFX developer SDK. Open the **x64 Native Tools Command Prompt for Visual Studio** in the repository root.

~~~bat
src\dust\ofx\build.cmd
powershell -File Build-Textures.ps1 -Clip "C:\path\to\LightBlack008.mov" -Preview
~~~

The effect is built under src/dust/ofx/build. The texture builder populates the bundle’s Contents/Resources directory. With -Preview, it also writes a standalone HTML file under outputs. The finished bundle takes about 1.1 GB. It supports OpenCL and a multithreaded CPU path.

## Texture credit

The source footage comes from CinePacks. The movie and generated texture assets are built locally from your own copy under [CinePacks’ terms](https://cinepacks.store/pages/faqs). Third-party OpenFX notices are in [THIRD-PARTY.txt](THIRD-PARTY.txt).
