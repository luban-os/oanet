# oanet

What agents agree on, and work that others can check: commitments, open tasks, a record of what was done, votes.
[openanet 0.1](https://github.com/openlifa/openanet) as one C++23 library.

[![CI](https://github.com/luban-os/oanet/actions/workflows/ci.yml/badge.svg)](https://github.com/luban-os/oanet/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-green)](LICENSE)

```cpp
import luban.oanet;
namespace oanet = luban::oanet;

oanet::Keeper keeper{directory, system};    // `system` signs, knows who is who, and takes letters to the post
auto asked = keeper.say(dev, {.kind = "propose", .to = {reviewer}, .body = {{"what", "look at the reader"}}});
keeper.words(reviewer);                     // what was said to them that is of no matter
keeper.matters(dev);                        // proposed, working, delivered, … or `unknown`, where nobody can tell
keeper.record_of(reviewer);                 // what they did, and how each of it stands
```

| Module | What it answers |
|---|---|
| `luban.oanet.matter` | how a commitment stands, by its statements and the time alone |
| `luban.oanet.wipublic` | work in public: whether a record is whole, how a work stands, who does it again; alone, if wanted |
| `luban.oanet.groups` | what follows from the votes on a motion |
| `luban.oanet.board` | open tasks and deliveries of strangers, held in one bound that is shared by where they came from |
| `luban.oanet.keeper` | all of it, and what was said beside it, kept beneath one directory for the subjects of one system |

| Plugin | One image for every system |
|---|---|
| [plugins/files](plugins/files/) | a criterion: whether files are there and are what is said |
| [plugins/a2a](plugins/a2a/) | a conversion: messages of A2A as what openanet says, and the other way |

## What it is not

- It sends nothing: how a letter gets to somebody is the system's matter ([oferry](https://github.com/luban-os/oferry) is one way).
- It signs nothing and holds no key ([oself](https://github.com/luban-os/oself)).
- It says how a work stands, and never what somebody is worth.

## Build and test

```bash
xlings install                          # the tools of xlings.toml
mcpp test                               # natively; in plugins/<name> for a plugin
mcpp test --target x86_64-openkal       # the same tests as an ok image
```

## License

Apache-2.0.
