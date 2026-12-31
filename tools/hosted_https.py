"""Trust a temporary localhost leaf only in the disposable GitHub-hosted native HTTPS jobs."""
import hashlib
import os
from pathlib import Path
import shutil
import ssl
import subprocess
import sys


def checked_folder():
    expected = {("darwin", "ARM64"): "build", ("win32", "X64"): "transport"}.get(
        (sys.platform, os.environ.get("RUNNER_ARCH")))
    if (os.environ.get("GITHUB_ACTIONS") != "true" or expected is None
            or os.environ.get("GITHUB_JOB") != expected
            or os.environ.get("RUNNER_ENVIRONMENT") != "github-hosted"):
        raise SystemExit("Only the disposable GitHub-hosted native HTTPS job may run this check")
    return Path(os.environ["RUNNER_TEMP"]).resolve() / "pagehound-localhost"


def install(leaf):
    folder = checked_folder()
    folder.mkdir(mode=0o700)
    cert = folder / "cert.pem"
    staging = folder / "new.pem"
    shutil.copyfile(leaf, staging)
    staging.replace(cert)
    if sys.platform == "win32":
        print("Installing the Windows loopback certificate", flush=True)
        subprocess.run(["certutil.exe", "-addstore", "Root", cert], check=True, timeout=30)
    else:
        print("Staged the macOS test certificate for libcurl", flush=True)


def cleanup():
    folder = checked_folder()
    cert = folder / "cert.pem"
    if cert.exists():
        print("Removing the loopback certificate", flush=True)
        if sys.platform == "win32":
            der = ssl.PEM_cert_to_DER_cert(cert.read_text("ascii"))
            # Match the exact Windows certificate store identifier.
            thumb = hashlib.sha1(der, usedforsecurity=False).hexdigest()
            subprocess.run(["pwsh", "-NoProfile", "-NonInteractive", "-Command",
                            "$ErrorActionPreference='Stop'; "
                            f"$leaf='Cert:\\LocalMachine\\Root\\{thumb}'; "
                            "if (Test-Path -LiteralPath $leaf) { Remove-Item -LiteralPath $leaf }; "
                            "if (Test-Path -LiteralPath $leaf) { throw 'Temporary certificate still installed' }"],
                           check=True, timeout=30)
        cert.unlink()
    if folder.exists():
        (folder / "new.pem").unlink(missing_ok=True)
        folder.rmdir()


if __name__ == "__main__":
    cleanup()
