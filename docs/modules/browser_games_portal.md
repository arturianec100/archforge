# Module: browser_games_portal

Max 150 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Name: `browser_games_portal`: confirmed.
- It wraps the JS SDK of one browser games portal. CrazyGames is the current candidate (verify): suggested.
- It is compiled only into builds for that portal. Builds without portal specifics exist (for example, without ads), and they do not include this module: confirmed.
- Its events are `ad_shown` and `ad_hidden`: confirmed.
- Portal pause and resume arrive as platform `PauseRequested` and `ResumeRequested` with source portal: confirmed.
- What the game pauses while an ad is shown is decided by the game with clock pause and eventloop timers: confirmed.

## Purpose
An adapter between one portal's JS SDK and the engine. It turns portal calls into platform events and gives the game one call to show an ad.
It is NOT the rule for what pauses during an ad (the game), NOT the JS bridge (jsbridge), and NOT the window (platform).

## Public API
- `init(PortalConfig)`: called once, before any other call.
- `request_ad()`: returns `Task<bool>` (eventloop). The result is true when the ad finished.
- `AdShown` and `AdHidden`: `Event` kinds of this module (platform). Pushed with `push_event`.

## Consumer summary
For agents of the game code that shows ads.
- Call `init` once before any other function (B1).
- `request_ad()` returns a Task; await it in a coroutine (B4).
- An ad produces `AdShown` and then `AdHidden` events, in that order (B2).
- Pausing during an ad is the game's choice: react to `AdShown` and `AdHidden` (Public API).
- Threading: loop thread only.

## Threading model
Loop thread only, the same thread as the JS callbacks of jsbridge on the web.

## Behavior rules
- B1: Calls made before `init` return false and queue no event.
- B2: `AdShown` is queued when the portal reports that an ad started; `AdHidden` when it reports the end. The order is kept.
- B3: The portal's pause and resume requests are queued as `PauseRequested` and `ResumeRequested` with source portal, in the order the SDK reports them (platform B12).
- B4: `request_ad()` returns false without an event when no ad is available.

## Design rules
- All JS goes through jsbridge wrappers; this module has no EM macros.
- The portal SDK script is loaded by the web page; the engine does not create the page (verify).
- The portal name is in config only, not in code.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/browser_games_portal_test.cpp, with a fake portal behind an interface.
- The fake reports start, end, pause and resume; check B2 and B3 through the platform queue.
- Calls before `init` return false (B1); no ad available gives false (B4).
Real SDK behavior is checked by hand in the portal's test environment.

## Decisions
None global.

