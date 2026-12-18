"""Exercise the actual executable with disposable ZIPs, including in data-free CI."""

from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zipfile


def demo_road():
    # One four-row road, encoded entirely as literal bytes in the DOS LZSS stream.
    literals = int("1100000000" * 56, 2).to_bytes(70, "big")
    return struct.pack("<5H", 4, 56, 8, 150, 120) + bytes(72 * 3 + 3) + literals


def test(work, exe, session, game):
    def run(*args, success=True):
        proc = subprocess.run([exe, "--saves", "prefs", *args], cwd=work, capture_output=True)
        if proc.returncode != (0 if success else 1):
            raise AssertionError((args, proc.returncode, proc.stderr))
        return proc.stdout

    roads = demo_road()
    (work / "ROADS.LZS").write_bytes(roads)
    expected = run("ROADS.LZS", "--list")
    assert b"Demo" in expected and b" 150 " in expected
    for name in ("ROADS.LZS", "DOS/Sky Roads/RoAds.lZs", "dos\\roads.lzs"):
        with zipfile.ZipFile(work / "game.ZIP", "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr("__MACOSX/ROADS.LZS", b"ignore")
            z.writestr(name, roads)
            z.writestr("../never-written", b"ignore")
        assert run("game.ZIP", "--list") == expected
        run("game.ZIP", "--play", "--frames", "1", success=False)

    # An invalid ZIP must not fall through to the valid ROADS.LZS beside it.
    archive = work / "skyroads.zip"
    for name, payload in (("readme", b""), ("../ROADS.LZS", roads), ("ROADS.LZS", roads + bytes(1048576))):
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr(name, payload)
        run(archive, "--list", success=False)
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_STORED) as z:
        z.writestr("ROADS.LZS", roads)
    (work / "ROADS.LZS").unlink()
    assert run("--list") == expected
    raw = archive.read_bytes()
    archive.write_bytes(raw.replace(roads, roads[:-1] + b"\x01"))
    run(archive, "--list", success=False)
    archive.write_bytes(raw[:24])
    run(archive, "--list", success=False)

    if game:
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
            for path in Path(game).iterdir():
                if path.suffix.lower() in (".lzs", ".dat", ".pcx", ".snd", ".rec", ".cfg"):
                    z.write(path, "DOS/SkyRoads/" + path.name.lower())
        before = archive.read_bytes()
        assert run(game, "--list") == run(archive, "--list")
        subprocess.run([session, archive], check=True, cwd=work)
        for args in (("--demo", "--frames", "120", "--filter", "sprites"), ("--image", "LOGO.PCX")):
            run(game, *args, "--shot", "folder.bmp")
            run(archive, *args, "--shot", "zip.bmp")
            assert (work / "folder.bmp").read_bytes() == (work / "zip.bmp").read_bytes()
        assert archive.read_bytes() == before
        assert not (work / "DOS").exists()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp) / "work"
        folder.mkdir()
        test(folder, *sys.argv[1:])
        assert not (folder.parent / "never-written").exists()
