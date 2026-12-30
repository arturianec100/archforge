# Terms

Words of this project that a reader cannot guess. Soft limit. One entry per term, definition only:
rules live in module docs and ADRs.

- **Scene**: a saved tree of named entities with their components, stored in a `.scn` file.
- **Scene instance**: the entities that one `instantiate` call creates from a scene.
- **Instantiate**: create the entities of a scene in a World, detached. Attaching them is a separate step.
- **Prefab**: a scene that is made to be instantiated many times. Technically it is an ordinary scene:
  there is no separate type, file extension or code path. The word is used in documents and chats,
  never in code (no names, no comments).
- **Base scene**: the scene that an instance was created from.
- **Override**: a value stored in an outer scene that replaces a value of a base scene for one instance.
