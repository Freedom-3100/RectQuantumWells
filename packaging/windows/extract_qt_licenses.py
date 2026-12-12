import hashlib
from pathlib import Path, PurePosixPath
import sys
import tarfile


archive_path = Path(sys.argv[1])
expected_hash = sys.argv[2]
archive_stem = sys.argv[3]
destination = Path(sys.argv[4])

with archive_path.open("rb") as archive_file:
    if hashlib.file_digest(archive_file, "sha256").hexdigest() != expected_hash:
        sys.exit(f"Qt source checksum mismatch for {archive_path.name}")

destination.mkdir()
with tarfile.open(archive_path, "r|xz") as archive:
    for entry in archive:
        parts = PurePosixPath(entry.name).parts
        if entry.isfile() and len(parts) == 3 and parts[:2] == (archive_stem, "LICENSES"):
            license_file = archive.extractfile(entry)
            (destination / parts[2]).write_bytes(license_file.read())

if not any(destination.iterdir()):
    sys.exit(f"No license files found in {archive_path.name}")
