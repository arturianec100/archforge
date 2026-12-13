# Module: input

Max 150 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent, once the Open items
that block it are closed. The reflection query used by bind_actions is not written yet (see Open).

## Requirements (from the human)
- Keyboard, mouse, gamepads and touch come from SDL3 on desktop and web (ADR-013): confirmed.
- Input is dropped during ExternalAdBreak, PlatformBackground, RenderContextLost and RenderContextRestoring. Dropped input is not queued: confirmed.
- Input is accepted during UserMenu, AuthoritativeMatchPause, AssetLoading and EditorSingleStep. It goes to the GUI only: confirmed.
- Game code reads no input during any pause: confirmed (2026-12-09).
- A pause requested by the player (UserMenu) does not drop input: confirmed.
- The pause mask comes from module clock. Input reads it and decides nothing else about pause: confirmed.
- Game code reads the state of actions during the frame, as in Godot, not the events: confirmed.
- The GUI reads an ordered stream of events, including key repeat and text input (UTF-8, IME): confirmed.
- An action has 0 or more bindings of each kind: keys, gamepad buttons, mouse buttons, gamepad axes: confirmed.
- Action names and bindings are set in the editor and stored as strings. Hashes are not used for names: confirmed.
- Bindings can be changed in a built release: defaults in res://, the player's changes in user://, which holds only differences: confirmed.
- Game code has one field of type `NamedAction<"name">` per action and fills it once at startup with `bind_actions`: confirmed.
- Two actions bound to one key both fire: confirmed.
- Keys are an own enum class (option A). SDL constants may still leak through headers: confirmed (2026-12-09).
- The Pause action is Esc by default and can be rebound, including to a gamepad button: confirmed.
- Multiple gamepads, hotplug events and touch by finger id: suggested by the chat, default.
- Action state is kept in bitsets indexed by the action's slot index: `dynamic_bitset` for actions, `std::bitset` for keys. Adding an action in a frame, in the editor, may grow the action state: confirmed (2026-12-09).

## Purpose
Keyboard, mouse, gamepad and touch events read from SDL3; the action system (names, bindings, reading
per frame); the GUI event stream; the pause filter; the player's pause request.
It is NOT the window (platform), NOT the loop (eventloop), NOT GUI widgets (ui_rml), NOT the pause mask
(clock), NOT file encoding (serialization), NOT field reflection (reflection).

## Public API
Namespaces (ADR-006): `InputActionTag` and `Handle<InputActionTag>` are in `arf`, because the name shows
the owner (default). `Key`, `MouseButton`, `GamepadButton`, `GamepadAxis`, `NamedAction`, the event kinds
and the free functions are in `arf::input` (default).
- `Key`, `MouseButton`, `GamepadButton`, `GamepadAxis`: enum class with our own stable names. SDL codes
  are mapped to them in input.cpp.
- `InputActionTag`: declared here, because `find_action` and the reads take `Handle<InputActionTag>`.
- `find_action(std::string_view name)`: returns `Handle<InputActionTag>`, empty if no action has that name (B17).
- `NamedAction<fixed_string Name>`: class template. Public field `handle` (`Handle<InputActionTag>`), static
  `name` (`std::string_view`), implicit conversion to `Handle<InputActionTag>`. Empty until `bind_actions` runs (B20).
- `bind_actions(Aggregate& actions)`: template in input.hpp. Visits every `NamedAction` field of the
  aggregate through a reflection query (defined in reflection.md, not written) and sets `handle` from
  `find_action(name)`. Logs each missing name with ARF_CHECK (B17). Called in main after config load and before the first frame.
- Reads of the frame state: `down(h)`, `just_pressed(h)`, `just_released(h)`, `strength(h)` in [0, 1],
  `axis(negative, positive)` in [-1, 1]. Each takes `Handle<InputActionTag>` (B11–B16).
- GUI stream: `take_input_events()` returns `std::vector<std::unique_ptr<InputEvent>>` and removes them
  from the queue (B1). `InputEvent` is a base with `kind()` and `kind_id()`, as `Event` in platform.
  Kinds: KeyDown, KeyUp (with a repeat flag), TextInput (UTF-8), MouseButtonDown and MouseButtonUp,
  MouseMotion, MouseWheel, GamepadButtonDown and GamepadButtonUp, GamepadAxisMoved, GamepadConnected,
  GamepadDisconnected, FingerDown, FingerUp, FingerMotion (with `finger_id`).
- `rebind(Handle<InputActionTag>, std::vector<Binding>)`: replaces all bindings of one action for this
  player and writes the difference from the default to user:// (B22). `Binding` is one key, mouse
  button, gamepad button or gamepad axis, with a dead zone for axes.
- `reset_binding(Handle<InputActionTag>)`: removes the difference, so the default applies again (B24).
- `set_input_source(InputSource*)`: test setter (ADR-007). `InputSource` is the interface that supplies
  SDL-shaped events per turn. The default reads SDL.
- Action table (hidden in input.cpp, ADR-007): one slot per action. A handle holds the slot index and a
  generation. Slot indices are dense: 0 to count-1, with no gaps (B28, B32).

## Consumer summary
For agents of other modules that read input or the action state.
- Read action state in the frame with `down`, `just_pressed`, `just_released`, `strength` and `axis`.
  All reads in one turn see the same values (B10).
- Store a `NamedAction` as a field and fill it once with `bind_actions`. Before that, its handle is empty
  and reads give false or 0 (B18, B20).
- An empty handle, or a handle whose generation is old, reads as false or 0 without a violation (B18, B29).
- While any pause reason is set, game code reads empty action state (B5). The GUI receives input events
  during accepting pauses (B4).
- Pressing the `Pause` action is handled by input: it pushes `PauseRequested` or `ResumeRequested` with
  source `User` (B6). Game code does not read `Pause`.
- Threading: loop thread only.

## Threading model
Loop thread only. SDL events are read on the loop thread. The GUI stream, the action state, `bind_actions`,
`find_action`, `rebind` and `reset_binding` are used from the loop thread only.

## Behavior rules
- B1: The GUI stream comes out in arrival order; `take_input_events` removes the events it returns.
- B2: Input read while a B3 reason is set is discarded: not queued and not delivered later.
- B3: The drop reasons are ExternalAdBreak, PlatformBackground, RenderContextLost and RenderContextRestoring.
  No other reason drops input.
- B4: While an accepting reason is set (UserMenu, AuthoritativeMatchPause, AssetLoading, EditorSingleStep)
  and no B3 reason is set, input goes to the GUI stream only.
- B5: While any pause reason is set, game code reads empty action state: `down` false, `just_*` false,
  `strength` 0, `axis` 0 (default).
- B6: When `Pause` is pressed in a turn: if `UserMenu` is clear in the mask read at the start of the turn,
  push `PauseRequested` with source `User`; otherwise push `ResumeRequested` with source `User` (default).
  A press under a B3 reason does nothing (B2).
- B7: Key repeat events go to the GUI only and never change `just_pressed` (default).
- B8: TextInput events go to the GUI only (default).
- B9: The pause mask is read once at the start of each turn. A change during a turn takes effect next turn
  (default; the same rule as clock B6).
- B10: The action state is a snapshot taken once per turn, after the platform pump. All reads in one turn
  see the same values (default).
- B11: A digital binding gives strength 1 while held and 0 otherwise (default).
- B12: An axis binding gives its value after its dead zone. The dead zone is per binding; default 0.2 (default, not measured).
- B13: `strength(action)` is the largest strength among its bindings, clamped to [0, 1] (default).
- B14: `down(action)` is true when strength is at least 0.5. `just_pressed` and `just_released` are true
  in the one turn in which `down` changed to true or to false (default).
- B15: `axis(negative, positive)` is `strength(positive) - strength(negative)`, in [-1, 1] (default; Godot style).
- B16: An action with no bindings is never down and has strength 0 (default).
- B17: `find_action` with an unknown name returns an empty handle; this is not a violation. `bind_actions`
  logs with ARF_CHECK each name it cannot find (default).
- B18: A read with an empty handle returns false or 0 without a violation (ADR-009, rule 2).
- B19: Two actions bound to the same key both get that key's state (confirmed).
- B20: Before `bind_actions` runs, every `NamedAction` handle is empty (default).
- B21: A handle stays valid across reloads of the bindings, as long as its action stays in the file (default).
  If an action is removed from the file, its handle becomes empty (see B32).
- B22: `rebind` replaces all bindings of one action with the given list for this player, and writes the
  difference from the default to user:// (default).
- B23: user:// holds only differences from res://. An action the player never changed takes the new
  defaults of a new release (confirmed).
- B24: `reset_binding` removes the difference for that action (default).
- B25: Disconnecting a gamepad clears its button and axis state; connecting one sends GamepadConnected (default).
- B26: Each finger is a separate stream of FingerDown, FingerMotion and FingerUp, identified by `finger_id` (default).
- B27: If two entries in the bindings file have the same action name, the first is used, and the second is
  logged with ARF_CHECK and ignored (default).
- B28: An action keeps its slot index between reloads of the bindings. The slot index changes only when
  the action is removed and a new action takes its slot (default; confirmed in chat 2026-12-09).
- B29: A handle whose generation differs from its slot's current generation is empty for every read:
  `down` false, `strength` 0 (default).
- B30: Adding an action while the game runs grows the action state. Existing bits and values keep their
  values; the new entries start at zero. Growth happens only when an action is added or the bindings are
  reloaded, never inside a read (default; confirmed in chat 2026-12-09).
- B31: A reload clears `just_pressed` and `just_released` of every action in the turn it happens (default).
- B32: A removed action frees its slot. Its generation increases at once, so every old handle reads as empty
  (default). The lowest free slot is reused first (default).
- B33: A freed slot's bits are cleared in the turn it is freed (default).

## Design rules
- Drop and accept reasons are one constexpr table in input.cpp, indexed by the bit number of `PauseReason`,
  one row per reason, as in clock. Adding a reason means one row.
- Input registers an `on_turn_begin` callback at startup, after platform's pump callback. The startup order
  guarantees this (default). The action snapshot is taken in that callback.
- Snapshot (default): key state is a `std::bitset` over the number of `Key` values, action state is a
  `dynamic_bitset` over slot indices, holding the current `down` and the previous `down`. `just_pressed` is
  `current & ~previous`, `just_released` is `previous & ~current`, computed by bit operations once per turn.
- `strength` and `axis` are one `float` per slot in a vector with the same indices as the bitsets (default).
- Growth (default): the bitsets and vectors are resized in place when an action is added or the bindings are
  reloaded. A new bit is zero. No growth happens in a read or in a snapshot.
- Action names are compared as strings only in `find_action` and `bind_actions`. No per-frame structure holds a string.
- Action names and bindings are loaded from res:// first, then user:// differences are applied. Only the
  serialization module does file I/O.
- The engine never writes res://. The editor writes it.
- Action names are compared as strings. No hash of a name is stored.
- Key, MouseButton, GamepadButton and GamepadAxis values are named by us; SDL codes are mapped in input.cpp only (default).
- No integer literal masks: pause reasons are used by name.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/input_test.cpp, with `FakeInputSource` in tests/input_fake.h, installed
with `set_input_source`. The fake supplies SDL-shaped events per turn; the test sets the pause mask through
clock's `pause_set`, and runs the turn callbacks explicitly. The test does not call SDL.
- GUI events come out in arrival order (B1).
- For each drop reason: an event read while it is set is gone, and is not delivered after it clears (B2, B3).
- For each accepting reason: the GUI gets the event and game state is empty (B4, B5).
- `Pause` pressed with `UserMenu` clear gives `PauseRequested` with source `User`; with `UserMenu` set gives
  `ResumeRequested`; under a drop reason gives nothing (B6, B2).
- Key repeat does not change `just_pressed` (B7).
- A mask change in the middle of a turn applies from the next turn (B9).
- strength, down threshold and axis for digital and analog bindings, with a test dead zone (B11–B15).
- Empty handle reads (B18); unknown name in `find_action` (B17).
- Two actions on one key (B19).
- `bind_actions` on a test aggregate: fills each handle, logs one missing name, leaves its handle empty (B17, B20).
  Blocked until reflection.md exists.
- Handle stays valid after a reload (B21). User file keeps only differences, and reset removes them (B22–B24),
  with in-memory fakes of vfs and serialization.
- Gamepad disconnect clears state (B25); finger ids stay separate (B26); duplicate name (B27).
- Slot index is stable across a reload (B28); an old handle after remove-and-reuse reads empty (B29, B32);
  adding an action keeps old bits and zeroes new ones (B30); reload clears just_* (B31); the freed bit is cleared (B33).

## Open
- Reflection query used by `bind_actions`: defined in reflection.md, not written. Blocks the implementation.
- Two-axis vector read: needs a `Vec2` type from math, not written.
- Mouse capture and relative mouse mode: not written.
- Touch gestures: not written.
- Keys that cannot be rebound (for example Esc in a UI dialog): not decided.
- Namespace placement (`arf` or `arf::input`) of the event kinds and of `NamedAction`: chosen by the ADR-006 rule above, not confirmed by the human.
- Decisions: ADR-013 (input through SDL3, text rewritten). Q-015 closed (option B).
