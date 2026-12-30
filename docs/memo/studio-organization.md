# Studio organization: code and documents

A memo of a chat on 2026-12-30, to read before planning the first big game. It is not part of the
document lifecycle, and no other document links to it. Nothing below is set up yet.

## Goal
- Release many small, complete games on browser portals instead of spending years on the first one.
- Each small game is built around one system (or a variation of a game module). These are real
  releases, not spikes.
- The systems accumulate, and a big game is later built from them.

## Repositories

    game_<name>/                  # one repository per game; game code, game docs in docs/
      frameworks/                 # submodule: archforge_frameworks
        engine/                   # submodule of frameworks: the engine and its docs
        docs/

    archforge_frameworks/         # all game systems
    game design notes/            # separate repository, name not chosen

## Decided
- No large monorepo.
- A game includes the engine only through frameworks. There is one copy of the engine, and the
  frameworks commit fixes the engine commit.
- archforge_frameworks holds the code of all systems as static libraries, plus their technical
  docs. Each system is one more module, documented like an engine module.
- Game design notes are not a submodule of the games: builds do not need them, and each game would
  keep its own stale copy. Attach the repository to a chat when design is discussed.

## Recommended practice
- One CMake target per system, so a game links only what it uses.
- Explicit registration. Self-registration through global objects can be dropped silently from a
  static library, and --whole-archive keeps unused code too.
- A system never depends on a game.
- Every small game states what it tests and when it is finished, so it does not grow into the
  big game.
- Keep intent ("what we want in the big game") apart from findings ("what a released game showed").
  Build the big game on the findings.

## Costs to expect
- An engine update goes engine -> frameworks -> game: up to three commits and three pushes.
  Setting push.recurseSubmodules=check catches a forgotten inner push.
- The engine breaks its API freely, so frameworks is adapted when its engine pin moves.
- A released game stays on its pinned commits. A hotfix may need a branch in frameworks and in
  the engine from those commits.
- Submodules are often in detached HEAD: switch to a branch before committing inside one.
- From a game, engine paths are frameworks/engine/docs/... and frameworks/engine/engine/...
- brief.mjs sees only its own repository. Collecting context from several repositories has to be
  written; this is probably the main work.

## Open
- The layout of the game design notes repository. Starting point: pillars (what the big game is
  and is not), a system map (systems, dependencies, order of the small games), findings per system.
- Where the design rules of one system live: in frameworks next to its module doc, or in the notes.
- How brief and pack scripts work across the three levels.
