# oanet-files

A criterion ([openanet 5.4](https://github.com/openlifa/openanet/blob/main/SPEC.md)): whether files are there, are the ones that are meant, and have words in them.

```json
{"files": {"src/reader.cpp": {"digest": "…", "has": ["return"], "has-not": ["TODO"]}}, "only": true}
```

A condition it does not know makes the finding `unclear`, never `pass`.

A plugin (`openkal.plugin`): `mcpp build --target x86_64-openkal` writes `liboanet-files.okso`, the same file for Linux, macOS and
Windows. Its host runs it held to what it is given.
