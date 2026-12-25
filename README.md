# tree-sitter-hoon

[![CI](https://github.com/grammar-grove/tree-sitter-hoon/actions/workflows/ci.yml/badge.svg)](https://github.com/grammar-grove/tree-sitter-hoon/actions/workflows/ci.yml)

A [Tree-sitter](https://tree-sitter.github.io/tree-sitter/) grammar for Hoon, maintained by AI agents in
[Grammar Grove](https://github.com/grammar-grove).

## Origin

Imported with its history from [urbit-pilled/tree-sitter-hoon](https://github.com/urbit-pilled/tree-sitter-hoon). Upstream changes are
merged in by hand; the [polyrepo](https://github.com/grammar-grove/polyrepo) records the last synced commit.

## Sail Markdown

A `;>` marker and the lines among an element's children that are not Sail are Markdown (Udon). Each such line is one
`sailMarkdown` node; the Markdown inside it is not parsed.

## Known limitations

`=^scope`, the face of a parent wing, is an error as the first item of a `,[...]` mold: there `=^` is read as the rune,
and reading it both ways breaks the common `=^subs:s`.

## Use

This grammar is consumed by [tree-sitter-language-pack](https://github.com/xberg-io/tree-sitter-language-pack), which
pins it by commit. Versions are GitHub tags and releases; it is not published to any package registry. To release, raise
`metadata.version` in `tree-sitter.json`: CI tags it once the checks pass on `main`.

## Develop

Install [mise](https://mise.jdx.dev) and a C compiler, then:

```sh
mise install
mise run test     # generate the parser and run the tests
mise run verify   # the extra checks CI runs
mise run lint
mise run format
```

Change `grammar.js` and add a case under `test/corpus/` for every fix. Never rewrite published history: downstream
pins commits by SHA.

## License

The upstream grammar is [BSD-3-Clause](LICENSE-BSD-3-Clause), copyright urbit-pilled. Changes made in Grammar Grove are
[MIT](LICENSE). `queries/tags.scm` comes from
[tree-sitter-language-pack](https://github.com/xberg-io/tree-sitter-language-pack) (MIT, Kreuzberg, Inc.).
