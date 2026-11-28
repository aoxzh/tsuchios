"""SDL2 display wrapper, matching the StockOS MOD Python app pattern."""

from __future__ import annotations

import ctypes
import os
import sys
import zipfile
from pathlib import Path

APP_DIR = Path(__file__).resolve().parent


def ensure_sdl2() -> bool:
    try:
        import sdl2  # noqa: F401
        return True
    except Exception:  # noqa: BLE001
        pass
    vendor = APP_DIR / "vendor"
    zpath = APP_DIR / "sdl2.zip"
    if zpath.exists():
        try:
            vendor.mkdir(parents=True, exist_ok=True)
            with zipfile.ZipFile(zpath) as z:
                z.extractall(vendor)
            # The bundled archive mirrors the device layout:
            # usr/lib/python3/dist-packages/sdl2/...
            pkg = vendor / "usr" / "lib" / "python3" / "dist-packages"
            sys.path.insert(0, str(pkg if pkg.exists() else vendor))
            import sdl2  # noqa: F401
            return True
        except Exception as exc:  # noqa: BLE001
            print(f"Could not load SDL2: {exc}")
    return False


class Display:
    def __init__(self, width: int = 720, height: int = 720) -> None:
        if not ensure_sdl2():
            raise RuntimeError("SDL2 is not available")
        import sdl2
        self.sdl2 = sdl2
        self.width = width
        self.height = height
        sdl2.SDL_Init(sdl2.SDL_INIT_VIDEO)
        sdl2.SDL_SetHint(sdl2.SDL_HINT_RENDER_SCALE_QUALITY, b"1")
        self.window = sdl2.SDL_CreateWindow(
            b"WordCraft", sdl2.SDL_WINDOWPOS_UNDEFINED, sdl2.SDL_WINDOWPOS_UNDEFINED,
            width, height, sdl2.SDL_WINDOW_FULLSCREEN_DESKTOP | sdl2.SDL_WINDOW_SHOWN,
        )
        if not self.window:
            raise RuntimeError(sdl2.SDL_GetError().decode())
        self.renderer = sdl2.SDL_CreateRenderer(self.window, -1, sdl2.SDL_RENDERER_ACCELERATED)
        if not self.renderer:
            self.renderer = sdl2.SDL_CreateRenderer(self.window, -1, sdl2.SDL_RENDERER_SOFTWARE)
        if not self.renderer:
            raise RuntimeError(sdl2.SDL_GetError().decode())
        self.texture = sdl2.SDL_CreateTexture(
            self.renderer, sdl2.SDL_PIXELFORMAT_RGBA32, sdl2.SDL_TEXTUREACCESS_STREAMING,
            width, height,
        )
        sdl2.SDL_SetTextureBlendMode(self.texture, sdl2.SDL_BLENDMODE_BLEND)

    def present(self, image) -> None:
        sdl2 = self.sdl2
        if image.mode != "RGBA":
            image = image.convert("RGBA")
        if image.size != (self.width, self.height):
            image = image.resize((self.width, self.height))
        data = image.tobytes()
        sdl2.SDL_UpdateTexture(self.texture, None, data, self.width * 4)
        sdl2.SDL_RenderClear(self.renderer)
        sdl2.SDL_RenderCopy(self.renderer, self.texture, None, None)
        sdl2.SDL_RenderPresent(self.renderer)

    def close(self) -> None:
        sdl2 = self.sdl2
        if getattr(self, "texture", None):
            sdl2.SDL_DestroyTexture(self.texture)
        if getattr(self, "renderer", None):
            sdl2.SDL_DestroyRenderer(self.renderer)
        if getattr(self, "window", None):
            sdl2.SDL_DestroyWindow(self.window)
        sdl2.SDL_Quit()
