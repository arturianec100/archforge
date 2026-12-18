# Module: input

Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Keyboard, mouse, gamepad and touch come from SDL3 on desktop and web (ADR-013). Touch gives raw events only; gestures are built by other code, not here. Several gamepads, hotplug and touch by finger id are in the first version: confirmed.
- Input is dropped during ExternalAdBreak, PlatformBackground, RenderContextLost and RenderContextRestoring, and is not queued. During UserMenu, AuthoritativeMatchPause, AssetLoading and EditorSingleStep input goes to the GUI only, and game code reads no input. A player's pause request does not drop input. The pause mask comes from clock: confirmed.
- Game code reads action state per frame, as in Godot. The GUI reads an ordered event stream with key repeat and UTF-8 text input: confirmed.
- An action has 0 or more bindings of each kind: keys, mouse buttons, mouse axes, gamepad buttons, gamepad axes. Two actions on one key both fire. Names and bindings are strings set in the editor; defaults in res://, the player's differences in user://: confirmed.
- Game code has one NamedAction field per action, filled once at startup by bind_actions: confirmed.
- Keys are an own enum class; SDL codes stay out of headers: confirmed.
- Pause: Esc (cannot be removed), plus keyboard F1 and gamepad Start by default. Keyboard backtick replaces F1 if a target browser takes F1 (verify by hand on Chrome and Firefox desktop). Other keys and gamepad buttons can be added: confirmed (2026-12-18).
- Mouse buttons, motion and wheel go to the GUI stream. Mouse axes (MoveX, MoveY, Wheel) feed actions as a value per turn (B35): confirmed.
- Cursor modes: visible, hidden, captured, confined, confined_hidden (Godot 4 names). Calls go through input and are applied by platform. The game chooses the key that releases the cursor and calls release_cursor; Esc is not a release key here: confirmed.

## Purpose
Keyboard, mouse, gamepad and touch events read from SDL3; the action system (names, bindings, reads per frame);
the GUI event stream; the pause filter; the player's pause request; the cursor-mode calls.
It is NOT the window (platform), NOT the loop (eventloop), NOT GUI widgets (ui_rml), NOT the pause mask
(clock), NOT file encoding (serialization), NOT field reflection (reflection), NOT gestures.

## Public API
Namespaces (ADR-006): `InputActionTag`, `Handle<InputActionTag>`, `Key`, `MouseButton`, `MouseAxis`,
`GamepadButton`, `GamepadAxis`, `NamedAction` and all event classes are in `arf`. Free functions are in `arf::input`.
- Key, mouse button, mouse axis, gamepad button and gamepad axis: enum classes with our own names. SDL codes are mapped in input.cpp only.
- Action handle: `Handle<InputActionTag>`. `find_action` gives the handle for a name; an unknown name gives an empty handle (B17).
- NamedAction: a class template over a fixed string name. It holds the name and a handle, converts implicitly to the handle, and stays empty until bind_actions runs (B20).
- bind_actions: takes an aggregate of NamedAction fields and fills each handle from its name, through the reflection visit (reflection.md; the visit gives references to the fields). Each missing name is logged (B17).
- Frame reads: down, just_pressed, just_released, strength (0 to 1), axis (one axis from a negative and a positive action, -1 to 1), and a two-axis read returning Vector2 from math. Each takes an action handle.
- delta: the sum of a mouse-axis action's values for this turn (B35). Not clamped.
- GUI stream: take_input_events returns the queued events in arrival order and removes them (B1). Event kinds: key down and up (with repeat flag), text input (UTF-8), mouse button down and up, mouse motion, mouse wheel, gamepad button down and up, gamepad axis moved, gamepad connected and disconnected, finger down, motion and up (with finger_id). Base class InputEvent with kind() and kind_id(), as platform's Event.
- rebind and reset_binding: change the player's bindings for one action and write the difference from the default to user:// (B22, B24).
- set_cursor_mode(Window&, CursorMode) and release_cursor(Window&): call platform and return its result (B37).
- set_input_source: test setter (ADR-007). InputSource supplies SDL-shaped events per turn; the default reads SDL.
- The action table is hidden in input.cpp.

## Consumer summary
For agents of other modules that read input or the action state.
- Read action state in the frame with down, just_pressed, just_released, strength, axis and delta. All reads in one turn see the same values (B10).
- Store each NamedAction as a field and fill them once with bind_actions. Before that, handles are empty and reads give false or 0 (B18, B20).
- An empty handle, or a handle whose generation is old, reads as false or 0 without a violation (B18, B29).
- While any pause reason is set, game code reads empty action state (B5). The GUI receives input events during accepting pauses (B4).
- Pressing the Pause action pushes PauseRequested or ResumeRequested with source User (B6). Game code does not read Pause.
- Cursor: set_cursor_mode and release_cursor are wrappers; the result comes from platform. Browser-released pointer lock arrives as CursorReleased (platform, B37).
- Threading: loop thread only.

## Threading model
Loop thread only. SDL events are read on the loop thread. The GUI stream, the action state, bind_actions, find_action,
rebind, reset_binding and the cursor calls are used from the loop thread only.

## Behavior rules
- B1: The GUI stream comes out in arrival order; take_input_events removes the events it returns.
- B2: Input read while a B3 reason is set is discarded: not queued and not delivered later.
- B3: The drop reasons are ExternalAdBreak, PlatformBackground, RenderContextLost and RenderContextRestoring. No other reason drops input.
- B4: While an accepting reason is set (UserMenu, AuthoritativeMatchPause, AssetLoading, EditorSingleStep) and no B3 reason is set, input goes to the GUI stream only.
- B5: While any pause reason is set, game code reads empty action state: down false, just_* false, strength 0, axis 0, delta 0 (default).
- B6: When Pause is pressed in a turn: if UserMenu is clear in the mask read at the start of the turn, push PauseRequested with source User; otherwise push ResumeRequested with source User (default). A press under a B3 reason does nothing (B2).
- B7: Key repeat goes to the GUI only and never changes just_pressed (default).
- B8: TextInput goes to the GUI only (default).
- B9: The pause mask is read once at the start of each turn; a change during a turn takes effect next turn (default; same rule as clock B6).
- B10: The action state is a snapshot taken once per turn, after the platform pump. All reads in one turn see the same values (default).
- B11: A digital binding gives strength 1 while held and 0 otherwise (default).
- B12: An axis binding gives its value after its dead zone. The dead zone is per binding; default 0.2 (default, not measured).
- B13: strength of an action is the largest strength among its bindings, clamped to [0, 1] (default).
- B14: down is true when strength is at least 0.5. just_pressed and just_released are true in the one turn in which down changed (default).
- B15: axis(negative, positive) is strength(positive) minus strength(negative), in [-1, 1] (default; Godot style).
- B16: An action with no bindings is never down and has strength 0 (default).
- B17: find_action with an unknown name returns an empty handle; this is not a violation. bind_actions logs each unknown name with ARF_CHECK (default).
- B18: A read with an empty handle returns false or 0 without a violation (ADR-009, rule 2).
- B19: Two actions bound to the same key both get that key's state (confirmed).
- B20: Before bind_actions runs, every NamedAction handle is empty (default).
- B21: A handle stays valid across reloads of the bindings, as long as its action stays in the file. If the action is removed, its handle becomes empty (B32).
- B22: rebind replaces all bindings of one action for this player and writes the difference from the default to user:// (default).
- B23: user:// holds only differences from res://. An action the player never changed takes the new defaults of a new release (confirmed).
- B24: reset_binding removes the difference for that action, so the default applies again (default).
- B25: Disconnecting a gamepad clears its button and axis state. Connecting one sends GamepadConnected (default).
- B26: Each finger is a separate stream of FingerDown, FingerMotion and FingerUp, identified by finger_id (default).
- B27: If two entries in the bindings file have the same action name, the first is used and the second is logged with ARF_CHECK and ignored (default).
- B28: An action keeps its slot index across reloads. The index changes only when the action is removed and a new action takes its slot (confirmed 2026-12-09).
- B29: A handle whose generation differs from its slot's current generation reads as empty (default).
- B30: Adding an action at run time grows the action state. Existing values keep their values; new entries start at zero. Growth happens only when an action is added or bindings are reloaded (confirmed 2026-12-09).
- B31: A reload clears just_pressed and just_released of every action in the turn it happens (default).
- B32: A removed action frees its slot. Its generation increases at once. The lowest free slot is reused first (default).
- B33: A freed slot's bits are cleared in the turn it is freed (default).
- B34: Mouse button events go to the GUI stream, and mouse-button bindings feed the action state under the rules of keys (default).
- B35: A mouse-axis binding (MoveX, MoveY, Wheel) does not affect down, just_*, strength or axis. Its value is read with delta: the sum over the turn of the event amounts times the binding's scale (default 1.0), zero when no event came in the turn, not clamped (decided 2026-12-18).
- B36: Pause keys reach the page while the pointer is captured, but Esc does not reach the page on web while the browser holds pointer lock (verify). Pause then works through its other bindings (F1, Start) (default).
- B37: set_cursor_mode and release_cursor keep no cursor state of their own. They return platform's result, including Unsupported (default).

## Design rules
- Drop and accept reasons are one constexpr table in input.cpp, indexed by the bit number of PauseReason, one row per reason, as in clock.
- Input registers an on_turn_begin callback after platform's pump callback. The action snapshot is taken in that callback (default).
- Snapshot (default): key state is a std::bitset over the Key values; action state is a dynamic_bitset over slot indices, holding the current down and the previous down. just_pressed is current & ~previous, just_released is previous & ~current, computed once per turn.
- strength, axis and delta are one float per slot in vectors with the same indices as the bitsets (default).
- Growth (default): bitsets and vectors are resized in place when an action is added or bindings are reloaded. No growth in a read or in a snapshot.
- Action names are compared as strings only in find_action and bind_actions. No per-frame structure holds a string or a name hash.
- Names and bindings load from res:// first, then user:// differences are applied. Only the serialization module does file I/O.
- The engine never writes res://. The editor writes it.
- Key, mouse button, mouse axis, gamepad button and gamepad axis values are named by us; SDL codes are mapped in input.cpp only (default).
- No integer literal masks: pause reasons are used by name.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/input_test.cpp, with FakeInputSource in tests/input_fake.h, installed with
set_input_source. The fake supplies SDL-shaped events per turn; the test sets the pause mask through clock's pause_set and
runs the turn callbacks explicitly. The test does not call SDL. Cursor calls are checked against platform's NullBackend (tests/platform_fake.h).
- GUI events come out in arrival order (B1).
- For each drop reason: an event read while it is set is gone and is not delivered after it clears (B2, B3).
- For each accepting reason: the GUI gets the event and game state is empty (B4, B5).
- Pause with UserMenu clear gives PauseRequested with source User; with UserMenu set, ResumeRequested; under a drop reason, nothing (B6, B2).
- Pause through F1 and through Start each work; Esc cannot be removed from Pause (B6, scenario of the Requirements).
- Key repeat does not change just_pressed (B7). A mask change in the middle of a turn applies from the next turn (B9).
- strength, down threshold and axis for digital and analog bindings, with a test dead zone (B11 to B15).
- delta: two mouse-motion events in one turn sum; a turn without events gives 0; a scale of 2 doubles it; delta is 0 under pause (B35, B5).
- Empty handle reads (B18); unknown name in find_action (B17); two actions on one key (B19).
- Mouse button binding feeds the action state; mouse motion does not (B34).
- bind_actions on a test aggregate: fills each handle, logs one missing name, leaves its handle empty (B17, B20).
- Handle stays valid after a reload (B21). User file keeps only differences; reset removes them (B22 to B24), with in-memory fakes of vfs and serialization.
- Gamepad disconnect clears state (B25); finger ids stay separate (B26); duplicate name (B27).
- Slot index stable across a reload (B28); an old handle after remove and reuse reads empty (B29, B32); adding an action keeps old values and zeroes new ones (B30); reload clears just_* (B31); freed bit is cleared (B33).
- set_cursor_mode and release_cursor pass the mode to platform and return its result, including Unsupported (B37).
- Browser rules B36 and the Esc behavior under pointer lock are checked by hand on the reference device, not in doctest.

## Decisions
- ADR-006 (namespaces), ADR-007 (global state), ADR-009 (errors), ADR-010 (tests), ADR-012 (integer types),
  ADR-013 (input through SDL3), ADR-018 (accessors), ADR-021 (math names).
- Q-015: closed by ADR-013 (option B).
- Pause keys (F1, Start, backtick fallback) and the cursor boundary with platform are recorded here, not in an ADR (module decisions).
