# SPDX-License-Identifier: MPL-2.0
"""A release's patches from many earlier versions (tools/release_patches.py), through the release
workflows' own steps: fetched, made and signed, tried with the car's code, published."""
import base64
import os
from pathlib import Path
import re
import struct
import sys
import unittest

import test_assets as fixture
from test_check_assets import checked_out
from test_patch import BUILD, program
import test_release_artifacts as app_release

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import release_patches  # noqa: E402

TOOL = ROOT / "tools/release_patches.py"
RELEASE = ROOT / ".github/workflows/release.yml"
run = fixture.run
# GitHub's side: releases/<tag>/<files>, a stable one unless its tag is in the file betas.
GH = """#!/usr/bin/env python3
import os, pathlib, shutil, sys
root, args = pathlib.Path(os.environ["GH_RELEASES"]), sys.argv[1:]
if args[:2] == ["release", "create"]:
    pathlib.Path(os.environ["GH_ARGS"]).write_text("\\n".join(args))
elif args[0] == "api":
    betas = (root / "betas").read_text().split()
    for tag in sorted(p.name for p in root.iterdir() if p.is_dir()):
        print(tag, str(tag in betas).lower(), " ".join(f.name for f in (root / tag).iterdir()), sep="\\t")
else:
    folder = pathlib.Path(args[args.index("--dir") + 1])
    folder.mkdir(parents=True, exist_ok=True)
    for i, arg in enumerate(args):
        if arg == "--pattern":
            shutil.copy(root / args[2] / args[i + 1], folder)
"""


class PickTests(unittest.TestCase):
    def pick(self, releases, version, **more):
        return [r[0] for r in release_patches.pick(releases, "nbt-manager", version, **more)]

    def test_many_stable_and_beta_versions_not_only_the_last(self):
        def release(version, beta):
            return f"v{version}", beta, [f"nbt-manager-{version}.nbtr", f"nbt-manager-{version}-x86.nbtr", "SHA256SUMS"]

        releases = [release(f"0.{n}.{p}", p > 0) for n in range(1, 31) for p in range(3)]
        picked = self.pick(releases, "0.30.0")
        self.assertEqual(picked[:10], [f"0.{n}.0" for n in range(29, 19, -1)])
        self.assertEqual(picked[10:], [f"0.{n}.{p}" for n in range(29, 19, -1) for p in (2, 1)])
        self.assertEqual(self.pick(releases, "0.4.0", after="0.2.1"), ["0.3.0", "0.3.2", "0.3.1", "0.2.2"])
        self.assertEqual(release_patches.pick(releases, "nbt-manager", "0.1.1"),
                         [("0.1.0", "v0.1.0", ["nbt-manager-0.1.0.nbtr", "nbt-manager-0.1.0-x86.nbtr"])])

    def test_another_application_s_and_test_tags_are_no_base(self):
        releases = [("nbt-test-1", True, ["nbt-manager-0.1.0.nbtr"]), ("v0.2.0", False, ["notes.txt"]),
                    ("aa-v0.3.0", False, ["aa-0.3.0.nbt"]), ("bb-v0.4.0", False, ["bb-0.4.0.nbt"])]
        self.assertEqual(self.pick(releases, "1.0.0"), [])
        self.assertEqual(release_patches.pick(releases, "aa", "1.0.0", prefix="aa-"),
                         [("0.3.0", "aa-v0.3.0", ["aa-0.3.0.nbt"])])


class PatchWorkflowTests(fixture.KeyFixture):
    def setUp(self):
        super().setUp()
        self.releases = self.dir / "releases"
        self.releases.mkdir()
        (self.releases / "betas").write_text("v1.1.0")
        (self.dir / "bin").mkdir()
        (self.dir / "bin/gh").write_text(GH)
        (self.dir / "bin/gh").chmod(0o755)
        self.env = dict(os.environ, PATH=f"{self.dir / 'bin'}:{os.environ['PATH']}", GH_RELEASES=str(self.releases),
                        GH_ARGS=str(self.dir / "gh-args"), GITHUB_REPOSITORY="o/r")

    def bash(self, script, folder, **env):
        return run("bash", "--noprofile", "--norc", "-eo", "pipefail", "-c", script, cwd=folder,
                   env=dict(self.env, **{k: str(v) for k, v in env.items()}))

    def tool(self, *args):
        return run("python3", TOOL, *args, env=self.env)

    def app(self, version, seed=1, key=None):
        """aa's published release: its package, of a program that is mostly the same in each."""
        folder = self.releases / f"v{version}"
        folder.mkdir()
        (self.dir / "source").write_bytes(program(seed, 300000, version.encode()))
        result = run("python3", ROOT / "tools/package.py", "--app", "aa", "--version", version, "--sequence", 5,
                     "--compat", "aa-1", "--key", key or self.key, "--output", folder / f"aa-{version}.nbt",
                     self.dir / "source")
        self.assertEqual(result.returncode, 0, result.stderr)

    def manager(self, folder, version, mark, payload):
        """A release as the tools see one: signed lines, then its files."""
        platform = {"": "qnx6.5-armv7le", "-x86": "qnx6.5-x86"}[mark]
        manifest = f"version={version}\nsequence=1\nplatform={platform}\n".encode()
        signed = struct.pack(">8sII", b"NBTRLS3\n", len(manifest), 384) + manifest
        signature = run("openssl", "dgst", "-sha256", "-sign", self.key, input=signed).stdout
        folder.mkdir(exist_ok=True)
        (folder / f"nbt-manager-{version}{mark}.nbtr").write_bytes(signed + signature + payload)

    def test_an_application_s_release_has_a_patch_from_each_earlier_version(self):
        for version in ("1.0.0", "1.1.0", "1.2.0"):
            self.app(version)
        self.app("0.9.0", key=self.other_key())  # not ours: no patch, and the release goes on
        self.app("0.8.0", seed=2)  # another program: its patch would be as large as the package
        job = self.dir / "sign-job"
        for path in checked_out("sign"):
            (job / "manager" / path).parent.mkdir(parents=True, exist_ok=True)
            run("cp", "-r", ROOT / path, job / "manager" / path)
        (job / "temp").mkdir()
        (job / "package.args").write_text("--app\naa\n--compat\naa-1\n")
        (job / "key.pem").write_bytes(self.public.read_bytes())
        (job / "evo").write_bytes(program(1, 300000, b"1.3.0"))
        names = dict(APP="aa", VERSION="1.3.0", TAG="v1.3.0")
        result = self.bash(app_release.run_script("Earlier versions, for the patches"), job, **names)
        self.assertEqual(result.returncode, 0, result.stderr)
        action = job / "manager/.github/actions/sign-package"
        script = (action / "action.yml").read_text().split("      run: |\n", 1)[1]
        script = "".join(line[8:] or "\n" for line in script.splitlines(keepends=True))
        self.assertIn("          earlier: earlier\n", app_release.step("Sign"))
        self.assertIn("          earlier: earlier\n", app_release.step("Sign for the original NBT (x86)"))
        result = self.bash(script, job, GITHUB_ACTION_PATH=action, RUNNER_TEMP=job / "temp", GITHUB_OUTPUT=job / "output",
                           SIGNING_KEY=base64.b64encode(self.key.read_bytes()).decode(), PUBLIC_KEY="key.pem",
                           ARGS="package.args", VERSION="1.3.0", SEQUENCE=1003000, PAYLOAD="evo", ASSETS="",
                           PLATFORM="", OUTPUT="signed/aa-1.3.0.nbt", EARLIER="earlier")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(b"::warning::no aa-1.3.0-from-0.9.0.nbtd", result.stdout)
        self.assertRegex(result.stdout, rb"aa-1\.3\.0-from-0\.8\.0\.nbtd: .*, left out")
        patches = [f"aa-1.3.0-from-{version}.nbtd" for version in ("1.0.0", "1.1.0", "1.2.0")]
        self.assertEqual({p.name for p in (job / "signed").iterdir()}, {*patches, "aa-1.3.0.nbt"})
        full = (job / "signed/aa-1.3.0.nbt").stat().st_size
        for name in patches:
            self.assertLess((job / "signed" / name).stat().st_size, full // 10)

        (job / "manager/build").mkdir()
        (job / "manager/build/nbt-apply-patch").symlink_to(BUILD / "nbt-apply-patch")
        verify = app_release.run_script("Try every patch on the version it is from")
        result = self.bash(verify, job, TAG="v1.3.0", PUBLIC_KEY="key.pem", GITHUB_OUTPUT=job / "sums")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.count(b": gives aa-1.3.0.nbt"), 3)
        sums = (job / "sums").read_text().split("<<EOF\n")[1].removesuffix("EOF\n").rstrip("\n")

        (job / "signed").rename(job / "dist")
        digest = fixture.sha((job / "dist/aa-1.3.0.nbt").read_bytes())
        env = dict(APP="aa", COMPAT="aa-1", VERSION="1.3.0", SEQUENCE="1", VERIFIED=digest, VERIFIED_X86="",
                   MANAGER="m@0", PUBLIC_KEY="", KEY_ID="", TAG="v1.3.0", SOURCE="0", TARGET="--verify-tag",
                   NOTES="none.md", PRERELEASE="true", GITHUB_SERVER_URL="https://github.com", GITHUB_RUN_ID="1")
        publish = app_release.run_script("Publish")
        result = self.bash(publish, job, VERIFIED_PATCHES=sums, **env)
        self.assertEqual(result.returncode, 0, result.stderr)
        sent = (self.dir / "gh-args").read_text().splitlines()
        self.assertEqual([a for a in sent if a.startswith("dist/")],
                         ["dist/aa-1.3.0.nbt", *(f"dist/{name}" for name in patches), "dist/SHA256SUMS"])
        self.assertEqual(run("sha256sum", "-c", "SHA256SUMS", cwd=job / "dist").returncode, 0)
        with (job / "dist" / patches[0]).open("ab") as patch:
            patch.write(b"x")
        self.assertIn(b"a patch differs from the verified one", self.bash(publish, job, VERIFIED_PATCHES=sums, **env).stdout)

    def other_key(self):
        key = self.dir / "other.pem"
        run("openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:3072", "-out", key)
        return key

    def test_the_manager_s_releases_have_them_per_unit_and_the_whole_one_compressed(self):
        versions = ("1.0.0", "1.1.0", "1.2.0")
        for version in versions:
            for mark in ("", "-x86") if version != "1.0.0" else ("",):  # that unit came later
                self.manager(self.releases / f"v{version}", version, mark,
                             program(1 if mark else 3, 300000, version.encode()) + bytes(300000))
        signed = self.dir / "signed"
        for mark in ("", "-x86"):
            self.manager(signed, "1.3.0", mark, program(1 if mark else 3, 300000, b"1.3.0") + bytes(300000))
        result = self.tool("fetch", "--repository", "o/r", "--name", "nbt-manager", "--version", "1.3.0",
                           "--output", self.dir / "earlier")
        self.assertEqual(result.returncode, 0, result.stderr)
        result = self.tool("make", "--bases", self.dir / "earlier", "--key", self.key, "--public", self.public,
                           *sorted(signed.glob("*.nbtr")))
        self.assertEqual(result.returncode, 0, result.stderr)
        made = {p.name for p in signed.glob("*.nbtd")}
        self.assertEqual(made, {f"nbt-manager-1.3.0{mark}-{what}.nbtd" for mark, whats in (
            ("", ["whole", *(f"from-{v}" for v in versions)]), ("-x86", ["whole", "from-1.1.0", "from-1.2.0"]))
            for what in whats})
        check = ("check", "--tool", BUILD / "nbt-apply-patch", "--public", self.public, "--repository", "o/r", signed)
        result = self.tool(*check)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.count(b": gives nbt-manager-1.3.0"), 7)
        # Under another version's name it is caught before it is published.
        (signed / "nbt-manager-1.3.0-from-1.0.0.nbtd").write_bytes(
            (signed / "nbt-manager-1.3.0-from-1.2.0.nbtd").read_bytes())
        result = self.tool(*check)
        self.assertEqual(result.returncode, 1)
        self.assertIn(b"nbt-manager-1.3.0-from-1.0.0.nbtd: patch: not made from the old version", result.stderr)

    def test_a_first_release_has_none(self):
        self.assertEqual(self.tool("fetch", "--repository", "o/r", "--name", "aa", "--version", "1.0.0",
                                   "--output", self.dir / "earlier").stdout, b"no earlier version\n")
        self.app("1.0.0")
        package = self.releases / "v1.0.0/aa-1.0.0.nbt"
        result = self.tool("make", "--bases", self.dir / "earlier", "--key", self.key, "--public", self.public, package)
        self.assertEqual((result.returncode, result.stdout), (0, b""), result.stderr)
        result = self.tool("check", "--tool", "none", "--public", self.public, "--repository", "o/r", package.parent)
        self.assertEqual((result.returncode, result.stdout), (0, b"no patches\n"), result.stderr)


class ManagerWorkflowTests(unittest.TestCase):
    """release.yml: the earlier releases come before the key, and every patch is tried."""

    def job(self, name):
        return re.search(rf"(?ms)^  {name}:\n.*?(?=^  [a-z-]+:\n|\Z)", RELEASE.read_text(encoding="utf-8")).group(0)

    def test_the_patches_are_made_where_the_key_is_and_tried_where_it_is_not(self):
        for name, after in (("sign", "0.58.1"), ("sign-dry-run", "0.0.0")):
            job = self.job(name)
            self.assertIn(f"--after {after} --output earlier", job)
            self.assertLess(job.index("release_patches.py fetch"), job.index("ci/sign_release.sh \"$key\" unsigned signed earlier"))
            for file in ("tools/release_patches.py", "tools/patch_package.py", "release/manager-public.pem"):
                self.assertIn(f"            {file}\n", job)
        self.assertIn("release_patches.py check --tool verifier/nbt-apply-patch", self.job("verify"))
        self.assertNotIn("secrets.", self.job("verify"))


if __name__ == "__main__":
    unittest.main()
