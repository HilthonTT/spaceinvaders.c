// The browser side of src/frontend/web.c, linked into the web build with
// --js-library.

addToLibrary({
  $spaceinvadersCursorOnPage: false,
  // Set when the saved files could not be loaded. Writing the data folder
  // back would then delete them from the browser's storage, so nothing is
  // written for the rest of the session.
  $spaceinvadersNoSave: false,
  // Set when the browser refused to go fullscreen, until the game asks.
  $spaceinvadersFullscreenRefused: false,
  // The fingers on the screen, in canvas pixels, for the touch controls.
  $spaceinvadersTouches: [],
  // Taps that began and ended between two calls of web_take_quick_taps,
  // which the game makes once a frame, and whether one has begun.
  $spaceinvadersQuickTaps: 0,
  $spaceinvadersTapBegun: false,

  web_init__deps: [
    "$FS",
    "$IDBFS",
    "$spaceinvadersCursorOnPage",
    "$spaceinvadersNoSave",
    "$spaceinvadersTouches",
    "$spaceinvadersQuickTaps",
    "$spaceinvadersTapBegun",
  ],
  web_init: () => {
    // The data folder lives in IndexedDB, so settings, high scores and
    // stats survive a reload. Loading it is asynchronous; the game starts
    // once it is done, or without it if it fails.
    try {
      FS.mkdirTree("/spaceinvaders");
      FS.mount(IDBFS, {}, "/spaceinvaders");
      FS.syncfs(true, (err) => {
        if (err) {
          console.warn("spaceinvaders: could not load browser storage", err);
          spaceinvadersNoSave = true;
        }
        _web_storage_ready();
      });
    } catch (err) {
      console.warn("spaceinvaders: browser storage is unavailable", err);
      spaceinvadersNoSave = true;
      _web_storage_ready();
    }

    // Browsers start audio paused until the player interacts with the page,
    // and miniaudio only resumes it on a click or touch. Key presses count
    // too, so the game has sound when played with only the keyboard.
    const resumeAudio = () => {
      const audio = window.miniaudio;
      if (
        audio &&
        audio.devices.some(
          (device) =>
            device && device.webaudio && device.webaudio.state !== "running",
        )
      ) {
        audio.unlock();
      }
    };
    for (const type of ["keydown", "pointerdown", "touchend"]) {
      document.addEventListener(type, resumeAudio, true);
    }

    // Whether the mouse is over the page, for the game's own cursor. A
    // finger moves the pointer too, but has no cursor.
    document.addEventListener("pointermove", (event) => {
      spaceinvadersCursorOnPage = event.pointerType === "mouse";
    });
    document.documentElement.addEventListener("pointerleave", () => {
      spaceinvadersCursorOnPage = false;
    });

    // Every finger on the screen, for the touch controls. raylib keeps
    // track of touches by their place in the list rather than by finger,
    // which mixes them up when one of several is lifted.
    const trackTouches = (event) => {
      const canvas = Module.canvas;
      const rect = canvas.getBoundingClientRect();
      const sx = rect.width > 0 ? canvas.width / rect.width : 1;
      const sy = rect.height > 0 ? canvas.height / rect.height : 1;
      spaceinvadersTouches.length = 0;
      for (const touch of event.touches) {
        spaceinvadersTouches.push({
          x: (touch.clientX - rect.left) * sx,
          y: (touch.clientY - rect.top) * sy,
        });
      }
      spaceinvadersCursorOnPage = false;

      // raylib only sees a finger that is down when a frame starts.
      if (event.type === "touchstart" && event.touches.length === 1) {
        spaceinvadersTapBegun = true;
      } else if (event.type === "touchend" && event.touches.length === 0 &&
                 spaceinvadersTapBegun) {
        spaceinvadersQuickTaps++;
        spaceinvadersTapBegun = false;
      }
    };
    for (const type of ["touchstart", "touchmove", "touchend", "touchcancel"]) {
      window.addEventListener(type, trackTouches, {
        capture: true,
        passive: true,
      });
    }
  },

  web_persist__deps: ["$FS", "$spaceinvadersNoSave"],
  web_persist: () => {
    if (spaceinvadersNoSave) {
      return;
    }
    FS.syncfs(false, (err) => {
      if (err) {
        console.warn("spaceinvaders: could not save to browser storage", err);
      }
    });
  },

  web_is_fullscreen: () =>
    document.fullscreenElement || document.webkitFullscreenElement ? 1 : 0,

  // The whole page goes fullscreen, and the game fits its canvas to the
  // window as it does to any other size. Browsers allow this only just
  // after a key press or tap, which is when the game asks.
  web_set_fullscreen__deps: ["$spaceinvadersFullscreenRefused"],
  web_set_fullscreen: (on) => {
    const page = document.documentElement;
    const current =
      document.fullscreenElement || document.webkitFullscreenElement;
    if (on && !current) {
      const request =
        page.requestFullscreen || page.webkitRequestFullscreen || null;
      if (!request) {
        spaceinvadersFullscreenRefused = true;
        return;
      }
      const result = request.call(page);
      if (result && result.catch) {
        result.catch(() => {
          spaceinvadersFullscreenRefused = true;
        });
      }
    } else if (!on && current) {
      const exit = document.exitFullscreen || document.webkitExitFullscreen;
      const result = exit.call(document);
      if (result && result.catch) {
        result.catch(() => {});
      }
    }
  },

  web_fullscreen_refused__deps: ["$spaceinvadersFullscreenRefused"],
  web_fullscreen_refused: () => {
    const refused = spaceinvadersFullscreenRefused;
    spaceinvadersFullscreenRefused = false;
    return refused ? 1 : 0;
  },

  web_cursor_on_page__deps: ["$spaceinvadersCursorOnPage"],
  web_cursor_on_page: () => (spaceinvadersCursorOnPage ? 1 : 0),

  web_touch_count__deps: ["$spaceinvadersTouches"],
  web_touch_count: () => spaceinvadersTouches.length,

  web_touch_x__deps: ["$spaceinvadersTouches"],
  web_touch_x: (i) =>
    spaceinvadersTouches[i] ? spaceinvadersTouches[i].x : 0,

  web_touch_y__deps: ["$spaceinvadersTouches"],
  web_touch_y: (i) =>
    spaceinvadersTouches[i] ? spaceinvadersTouches[i].y : 0,

  web_touch_screen: () =>
    window.matchMedia && window.matchMedia("(pointer: coarse)").matches
      ? 1
      : 0,

  web_take_quick_taps__deps: [
    "$spaceinvadersQuickTaps",
    "$spaceinvadersTapBegun",
  ],
  web_take_quick_taps: () => {
    const taps = spaceinvadersQuickTaps;
    spaceinvadersQuickTaps = 0;
    spaceinvadersTapBegun = false;
    return taps;
  },

  web_view_width: () => window.innerWidth,
  web_view_height: () => window.innerHeight,
  web_pixel_ratio: () => window.devicePixelRatio || 1,

  web_show_canvas: (width, height) => {
    const style = Module.canvas.style;
    style.width = width + "px";
    style.height = height + "px";
  },
});
