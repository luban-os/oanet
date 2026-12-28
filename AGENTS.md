# AGENTS.md

`luban-os/oanet` implements [openanet](https://github.com/openlifa/openanet) and nothing else ([README.md](README.md)).

- **What follows from statements is a function of them and the time.** No state is kept beside them: what a matter is, a
  record or a vote is read from what was signed, each time.
- **It knows its system by one interface**, `System` in `src/keeper.cppm`: it signs, knows subjects and posts. Never import
  luban, agentsys or oferry: luban puts them together. All of it works where nothing carries letters.
- **`unknown` is an answer.** That nobody can tell is never a failure, and never a success.
- **What strangers bring is held in one bound**, shared by the neighbour it came through (`Shares`).
- **It judges nobody.** How a work stands follows from what others found; what somebody is trusted with is agentsys'.
- **`wipublic` uses no other part**: a person or a package has it alone.
- The names of other protocols are in `plugins/` alone.
- A rule is changed in openanet first, with its vectors, and then here.

## Code

- C++23 modules, `import std;`. **A module is one `.cppm`**: the exported interface first, then `module :private;` with
  every implementation. Before the fragment: no preprocessor directive, unnamed namespace, namespace-scope `static` or
  using directive. No platform code.
- What can fail returns `std::expected` and says why in a line. What is refused of what came is not told to whoever sent it.
- Types are `PascalCase`, functions and variables `snake_case`, constants `kName`, members end in `_`. A comment states
  why, not what the next line does.
- Dependencies are the standards and general libraries `tools/allowed.txt` lists.

## Tests, documents, changes

- Tests are mcpplibs.mtest programs (`tests/unit`, `plugins/*/tests`); a case of `tests/unit` names the requirement of
  `tests/ledgers/` it meets with `clause{"ID"}`. One image for each processor is built once and runs on Linux, macOS and
  Windows.
- Each package has a `README.md` of at most 50 lines, which states what is implemented.
- Every change is a pull request; commits are `<type>: <description>`, English, without attribution lines.
  `python3 -I tools/lint.py` checks what can be checked; the file is the same in the repositories of luban-os.
