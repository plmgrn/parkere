#!/usr/bin/env python3
"""Dump the include graph of the project as facts for the architecture review.

Usage: python tools/include_graph.py src docs/include_graph.md
"""
import re
import sys
from collections import defaultdict
from pathlib import Path

#only project includes with quotes are matched, <system> headers are ignored
INCLUDE_RE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.MULTILINE)
EXTS = {".h", ".hpp", ".cpp", ".cc", ".cxx"}


def collect_files(root: Path) -> set[Path]:
    """Return all C++ source and header files under root as resolved paths."""
    return {p.resolve() for p in root.rglob("*") if p.suffix in EXTS}


def resolve(inc: str, includer: Path, root: Path, files: set[Path]):
    """Resolve an include string to a project file, or None if not found."""
    # Match the source-root, math, and vendored include roots declared by CMake.
    for base in (includer.parent, root, root / "math", root / "third_party"):
        cand = (base / inc).resolve()
        if cand in files:
            return cand
    return None


def folder_of(path: Path, root: Path) -> str:
    """Folder of a file relative to the source root, as a posix string."""
    return path.relative_to(root).parent.as_posix()


def find_cycles(graph: dict) -> list[list]:
    """Tarjan strongly connected components, returns only groups with a real cycle."""
    index, low, on_stack, stack, out = {}, {}, set(), [], []
    counter = [0]

    def visit(v):
        index[v] = low[v] = counter[0]
        counter[0] += 1
        stack.append(v)
        on_stack.add(v)
        for w in graph.get(v, ()):
            if w not in index:
                visit(w)
                low[v] = min(low[v], low[w])
            elif w in on_stack:
                low[v] = min(low[v], index[w])
        #v is the root of a component, pop the whole component
        if low[v] == index[v]:
            comp = []
            while True:
                w = stack.pop()
                on_stack.discard(w)
                comp.append(w)
                if w == v:
                    break
            if len(comp) > 1:
                out.append(comp)

    sys.setrecursionlimit(10000)  #deep include chains in a big project
    for v in list(graph):
        if v not in index:
            visit(v)
    return out


def main(src: str, out_path: str) -> None:
    root = Path(src).resolve()
    files = collect_files(root)
    file_edges = defaultdict(set)
    folder_edges = defaultdict(int)
    unresolved = []

    for f in sorted(files):
        for inc in INCLUDE_RE.findall(f.read_text(encoding="utf-8", errors="replace")):
            target = resolve(inc, f, root, files)
            if target is None:
                unresolved.append((f.relative_to(root).as_posix(), inc))
                continue
            file_edges[f].add(target)
            a, b = folder_of(f, root), folder_of(target, root)
            if a != b:
                folder_edges[(a, b)] += 1  #count cross folder includes

    folder_graph = defaultdict(set)
    for (a, b) in folder_edges:
        folder_graph[a].add(b)

    fan_out = sorted(((len(v), k) for k, v in file_edges.items()), reverse=True)[:15]
    fan_in = defaultdict(int)
    for targets in file_edges.values():
        for t in targets:
            fan_in[t] += 1

    rel = lambda p: p.relative_to(root).as_posix()
    lines = [f"# Include graph facts ({len(files)} files)", "", "## Folder dependencies (from -> to, include count)"]
    lines += [f"- {a} -> {b} ({n})" for (a, b), n in sorted(folder_edges.items())]
    lines += ["", "## Folder cycles"]
    lines += [f"- {' <-> '.join(sorted(c))}" for c in find_cycles(folder_graph)] or ["- none"]
    lines += ["", "## File cycles"]
    lines += [f"- {' <-> '.join(sorted(rel(p) for p in c))}" for c in find_cycles(file_edges)] or ["- none"]
    lines += ["", "## Top 15 files by fan-out (includes the most)"]
    lines += [f"- {rel(k)}: {n}" for n, k in fan_out]
    lines += ["", "## Top 15 files by fan-in (included by the most)"]
    lines += [f"- {rel(k)}: {n}" for k, n in sorted(fan_in.items(), key=lambda kv: -kv[1])[:15]]
    lines += ["", "## Unresolved includes"]
    lines += [f"- {f}: {inc}" for f, inc in unresolved] or ["- none"]

    Path(out_path).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"wrote {out_path}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])