"""Trust a temporary localhost leaf only in the disposable native transport job."""
import hashlib
import os
from pathlib import Path
import shutil
import ssl
import subprocess
import sys


def checked_folder():
    if (os.environ.get("GITHUB_ACTIONS") != "true" or os.environ.get("GITHUB_JOB") != "transport"
            or os.environ.get("RUNNER_ENVIRONMENT") != "github-hosted"
            or (sys.platform, os.environ.get("RUNNER_ARCH")) not in (("darwin", "ARM64"), ("win32", "X64"))):
        raise SystemExit("Only the disposable GitHub-hosted transport job may run this check")
    return Path(os.environ["RUNNER_TEMP"]).resolve() / "pagehound-localhost"


def install(leaf):
    folder = checked_folder()
    folder.mkdir(mode=0o700)
    cert = folder / "cert.pem"
    staging = folder / "new.pem"
    shutil.copyfile(leaf, staging)
    staging.replace(cert)
    if sys.platform == "darwin":
        subprocess.run(["sudo", "-n", "/usr/bin/security", "add-trusted-cert", "-d", "-r", "trustRoot",
                        "-p", "ssl", "-s", "localhost", "-k", "/Library/Keychains/System.keychain", cert], check=True)
    else:
        subprocess.run(["certutil.exe", "-addstore", "Root", cert], check=True)
    (folder / "installed").touch()


def cleanup():
    folder = checked_folder()
    cert = folder / "cert.pem"
    marker = folder / "installed"
    if cert.exists():
        der = ssl.PEM_cert_to_DER_cert(cert.read_text("ascii"))
        if sys.platform == "darwin":
            security = ["sudo", "-n", "/usr/bin/security"]
            store = "/Library/Keychains/System.keychain"
            digest = hashlib.sha256(der).hexdigest().upper()

            def present():
                listing = subprocess.check_output(security + ["find-certificate", "-a", "-Z", store])
                return digest.encode() in listing.upper()

            # A failed installation may leave a certificate without a trust
            # setting. Remember removal if the keychain delete needs a retry.
            subprocess.run(security + ["remove-trusted-cert", "-d", cert], check=marker.exists())
            marker.unlink(missing_ok=True)
            if present():
                subprocess.run(security + ["delete-certificate", "-Z", digest, store], check=True)
            if present():
                raise RuntimeError("Temporary localhost certificate still installed")
        else:
            # Match the exact Windows certificate store identifier.
            thumb = hashlib.sha1(der, usedforsecurity=False).hexdigest()
            subprocess.run(["pwsh", "-NoProfile", "-NonInteractive", "-Command",
                            "$ErrorActionPreference='Stop'; "
                            f"$leaf='Cert:\\LocalMachine\\Root\\{thumb}'; "
                            "if (Test-Path -LiteralPath $leaf) { Remove-Item -LiteralPath $leaf }; "
                            "if (Test-Path -LiteralPath $leaf) { throw 'Temporary certificate still installed' }"],
                           check=True)
        cert.unlink()
    if folder.exists():
        marker.unlink(missing_ok=True)
        (folder / "new.pem").unlink(missing_ok=True)
        folder.rmdir()


if __name__ == "__main__":
    cleanup()
