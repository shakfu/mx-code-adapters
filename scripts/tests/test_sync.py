# SPDX-License-Identifier: MIT
"""Tests for scripts/sync.py on a fake adapters repo and host."""
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import sync  # noqa: E402


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)


def make_repo(root):
    """Adapters `a_code` (grammars g1, g2) and `b_code` (no grammar)."""
    write(root / "source/projects/a_code/CMakeLists.txt",
          "GRAMMARS ${X}/../../thirdparty/g1/src ${X}/../../thirdparty/g2/src\n")
    write(root / "source/projects/a_code/a.cpp", "a1")
    write(root / "source/projects/a_code/tests/t.cpp", "t1")
    write(root / "source/thirdparty/g1/src/parser.c", "p1")
    write(root / "source/thirdparty/g2/src/parser.c", "q1")
    write(root / "source/projects/b_code/CMakeLists.txt", "SOURCES b.cpp\n")
    write(root / "source/projects/b_code/b.cpp", "b1")
    return root


def make_host(host, repo):
    """A host in step with `a_code`, without g2, with its own LICENSE.md."""
    for rel in ["source/projects/a_code/CMakeLists.txt", "source/projects/a_code/a.cpp",
                "source/projects/a_code/tests/t.cpp", "source/thirdparty/g1/src/parser.c"]:
        write(host / rel, (repo / rel).read_text())
    write(host / "source/projects/a_code/LICENSE.md", "host license")
    return host


def run(mode, host, repo, names=None):
    lines = []
    status = sync.run(mode, host, names, root=repo, out=lines.append)
    return status, lines


def test_thirdparty_dirs_read_from_cmakelists(tmp_path):
    repo = make_repo(tmp_path / "repo")
    assert sync.thirdparty_dirs(repo / "source/projects/a_code") == ["g1", "g2"]
    assert sync.thirdparty_dirs(repo / "source/projects/b_code") == []


def test_check_in_step(tmp_path):
    repo = make_repo(tmp_path / "repo")
    host = make_host(tmp_path / "host", repo)
    status, lines = run("check", host, repo)
    assert status == 0
    assert lines == ["thirdparty/g2: not in host, skipped", "in step"]


def test_check_reports_changed_missing_extra(tmp_path):
    repo = make_repo(tmp_path / "repo")
    host = make_host(tmp_path / "host", repo)
    write(host / "source/projects/a_code/a.cpp", "edited in host")
    (host / "source/projects/a_code/tests/t.cpp").unlink()
    write(host / "source/projects/a_code/old.cpp", "stale")
    write(host / "source/thirdparty/g1/README.md", "host notes")
    status, lines = run("check", host, repo)
    assert status == 1
    assert "changed  projects/a_code/a.cpp" in lines
    assert "missing  projects/a_code/tests/t.cpp" in lines
    assert "extra    projects/a_code/old.cpp" in lines
    assert "extra    thirdparty/g1/README.md" in lines
    assert not any("LICENSE.md" in line for line in lines)
    assert (host / "source/projects/a_code/a.cpp").read_text() == "edited in host"


def test_copy_updates_and_deletes_only_in_adapter_folder(tmp_path):
    repo = make_repo(tmp_path / "repo")
    host = make_host(tmp_path / "host", repo)
    write(repo / "source/projects/a_code/a.cpp", "a2")
    write(repo / "source/thirdparty/g1/src/parser.c", "p2")
    write(host / "source/projects/a_code/old/old.cpp", "stale")
    write(host / "source/thirdparty/g1/README.md", "host notes")
    status, lines = run("copy", host, repo)
    assert status == 0
    assert lines[-1] == "copied 2, deleted 1"
    assert (host / "source/projects/a_code/a.cpp").read_text() == "a2"
    assert (host / "source/thirdparty/g1/src/parser.c").read_text() == "p2"
    assert not (host / "source/projects/a_code/old").exists()
    assert (host / "source/projects/a_code/LICENSE.md").read_text() == "host license"
    assert (host / "source/thirdparty/g1/README.md").exists()
    assert not (host / "source/thirdparty/g2").exists()
    assert run("check", host, repo)[0] == 1  # README.md stays extra
    (host / "source/thirdparty/g1/README.md").unlink()
    assert run("check", host, repo)[0] == 0


def test_check_after_copy_with_equal_size_and_mtime(tmp_path):
    """Windows' clock can give files written in a row one mtime."""
    repo = make_repo(tmp_path / "repo")
    host = make_host(tmp_path / "host", repo)
    write(repo / "source/projects/a_code/a.cpp", "a2")
    for top in (repo, host):
        os.utime(top / "source/projects/a_code/a.cpp", (1e9, 1e9))
    assert run("copy", host, repo)[0] == 0
    assert run("check", host, repo)[0] == 0


def test_default_adapters_are_those_in_host(tmp_path):
    repo = make_repo(tmp_path / "repo")
    host = make_host(tmp_path / "host", repo)
    _, lines = run("check", host, repo)
    assert not any("b_code" in line for line in lines)


def test_named_adapter_is_added_to_host(tmp_path):
    repo = make_repo(tmp_path / "repo")
    host = make_host(tmp_path / "host", repo)
    status, _ = run("copy", host, repo, ["b_code"])
    assert status == 0
    assert (host / "source/projects/b_code/b.cpp").read_text() == "b1"


def test_unknown_adapter_and_empty_host(tmp_path):
    repo = make_repo(tmp_path / "repo")
    host = make_host(tmp_path / "host", repo)
    status, lines = run("check", host, repo, ["nope"])
    assert status == 2 and "unknown adapter: nope" in lines[0]
    empty = tmp_path / "empty"
    empty.mkdir()
    status, lines = run("check", empty, repo)
    assert status == 2


def test_ignored_files(tmp_path):
    repo = make_repo(tmp_path / "repo")
    host = make_host(tmp_path / "host", repo)
    write(host / "source/projects/a_code/.DS_Store", "x")
    write(host / "source/projects/a_code/__pycache__/m.pyc", "x")
    assert run("check", host, repo)[0] == 0
