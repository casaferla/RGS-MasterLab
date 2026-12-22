"""Full-length AlbumDB stereo masters (CC BY 4.0), independent corpus sources.

The example automatic-mix archive proved too short or lacked required native
support (CI135). Full stereo masters are a separate same-album category, not
replacement same-song human/automatic mix claims.
"""
from pathlib import PurePosixPath
import wave
import zipfile

from l3_public_music_corpus import RATE, SECONDS, LICENSE, ALBUM_SOURCE, acquire, digest, validate_wav_geometry, wav_excerpt

MASTERS_URL = "https://zenodo.org/records/19683001/files/masters_stereo.zip?download=1"
MASTERS_MD5 = "06ff09dfe1d03788c71071b419eb0366"
# First successful independent CI136 acquisition, artifact 15599052833.
MASTERS_SHA256 = "15a4f1bf427a5e961620b2ad6c066ae7d11df940465abf2b5ec17f03af3fa088"
MASTERS_DOWNLOAD_LIMIT = 400 * 1024 * 1024
MEMBER_LIMIT = 96 * 1024 * 1024
MASTER_IDS = ("album_master_a", "album_master_b", "album_master_c", "album_master_d")


def select_masters(archive, count=len(MASTER_IDS)):
    """Select by published archive order-independent name and physical geometry.

    Never rank source tracks by native matching scores or duplicate PCM to meet
    the duration threshold. Native D02 and all other gates still decide support.
    """
    if not 1 <= count <= len(MASTER_IDS):
        raise ValueError("invalid bounded master selection count")
    entries = [item for item in archive.infolist()
               if not item.is_dir() and PurePosixPath(item.filename).suffix.lower() == ".wav"
               and not any(part.startswith(".") or part == "__MACOSX" for part in PurePosixPath(item.filename).parts)]
    names = [item.filename for item in entries]
    if len(set(names)) != len(names):
        raise ValueError("ambiguous full AlbumDB master names")
    selected = []
    for item in sorted(entries, key=lambda x: x.filename):
        if not 0 < item.file_size <= MEMBER_LIMIT:
            continue
        try:
            with archive.open(item) as src, wave.open(src, "rb") as w:
                validate_wav_geometry(w)
                frames = w.getnframes()
                if frames >= RATE * SECONDS:
                    selected.append((item, frames))
        except (OSError, EOFError, ValueError, wave.Error):
            continue
        if len(selected) == count:
            return selected
    raise ValueError("not enough physically adequate full stereo masters")


def prepare_masters(cache, out):
    """Download only the published stereo archive; do not extract entire album."""
    sources, errors = {}, {}
    archive_path = cache / "albumdb-masters-stereo.zip"
    try:
        acquire(archive_path, MASTERS_URL, "md5", MASTERS_MD5, limit=MASTERS_DOWNLOAD_LIMIT)
        archive_sha = digest(archive_path)
        if archive_sha != MASTERS_SHA256:
            raise ValueError("full AlbumDB archive SHA256 differs from CI136 witness")
        with zipfile.ZipFile(archive_path) as archive:
            selected = select_masters(archive)
            for name, (item, frames) in zip(MASTER_IDS, selected):
                target = out / (name + ".wav")
                with archive.open(item) as src:
                    wav_excerpt(src, target)
                sources[name] = dict(creator="Tom McKenzie; dataset Thomas McKenzie, Eloi Moliner Juanpere, Alec Wright",
                                     title=item.filename, source=ALBUM_SOURCE, license=LICENSE, original_url=MASTERS_URL,
                                     upstream_md5=MASTERS_MD5, original_sha256=archive_sha,
                                     archive_member=item.filename, original_frames=frames,
                                     excerpt_frames=RATE * SECONDS, sha256=digest(target),
                                     changes=f"first {SECONDS} seconds of full stereo master; original PCM retained")
    except (OSError, EOFError, ValueError, wave.Error, zipfile.BadZipFile) as error:
        # Keep independent pairs available when a single source is unavailable.
        for name in MASTER_IDS:
            if name not in sources:
                errors[name] = str(error)
    return sources, errors
