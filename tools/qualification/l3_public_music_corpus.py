"""Acquire licensed lossless excerpts and exercise the existing native L3 harness.
No quality floor, no solver policy changes, no audio redistribution in CI artifacts.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time
from urllib.error import HTTPError, URLError
from urllib.parse import quote
from urllib.request import Request, urlopen
import wave
import zipfile

from l3_public_music_endpoints import fixed_scores, observed_endpoint, phase_timing, summarize

LICENSE = "https://creativecommons.org/licenses/by/4.0/"
ALBUM_URL = "https://zenodo.org/records/19683001/files/example_usage_automatic_mixing.zip?download=1"
ALBUM_MD5 = "f1b3d1195d94bd2aa1c42c559a0e3abd"
ALBUM_SHA256 = "dbc4ddacc96d229221426ed10a207b5828a9ba035dd4caf5453cafb163e8c3a4"
ALBUM_SOURCE = "https://doi.org/10.5281/zenodo.19683001"
BUCKLEY = {
    "origami": ("'Origami' (Chill Electro-Jazz CC-BY) - Scott Buckley.oga",
                "b406cdfae839fe1d2be1bc17a420ce7117b59fb8",
                "https://www.scottbuckley.com.au/2025/11/new-library-track-origami/"),
    "eyes": ("Scott Buckley - Eyes In The Void.oga",
             "7f055ad3c37b3e9128ab6486f4a6f711d698a987",
             "https://www.scottbuckley.com.au/library/eyes-in-the-void/"),
}
# Original lossless SHA-256 verified by the actual CI133 acquisition;
# independent of the excerpt duration, which changed in CI134.
BUCKLEY_SHA256 = {
    "origami": "fe21b88afe2fb11d8d1b3d19311ef446980f601deafd2816efecf4906d9ad1f4",
    "eyes": "124412f30e457da0a329b62d462fa6f26b03eb66758be230f34eb8f6e900e8c7",
}
RATE = 44100
SECONDS = 120
MIN_REFERENCE_GRADE_SECONDS = 60
# D02 needs >=60 s ACTIVE plus >=100 retained ST windows. A 120 s
# window allows programme silence but never certifies activity by duration.
PAIRS = (
    ("album-masters-a-b", "album_master_a", "album_master_b", "different songs, same indie album stereo masters"),
    ("album-masters-c-d", "album_master_c", "album_master_d", "different songs, same indie album stereo masters"),
    ("cross-genre-jazz-orchestral", "origami", "eyes", "different-song deliberately challenging"),
)


# Directional stress cases reuse the exact six already licensed source tracks.
# Report as correlated directional cases, not six new recordings.
ENDPOINT_PAIRS = PAIRS + tuple(
    (case + "-reverse", reference, source, category + "; reversed direction")
    for case, source, reference, category in PAIRS
)


# CI135 rejected these exact example pairs before a valid search. Keep this
# evidence distinct from the outcomes of the new, predeclared full-master pairs.
HISTORICAL_EXCLUSIONS = (
    dict(id="indie-raw-human", archive_md5=ALBUM_MD5, archive_sha256=ALBUM_SHA256,
         reason="physical common duration 34.492 s below required 60 s", run_id=46865689610),
    dict(id="indie-auto-human", archive_md5=ALBUM_MD5, archive_sha256=ALBUM_SHA256,
         reason="native Dynamics coverage 0.595073891626; D02 unavailable", run_id=46865689610),
)


def digest(path, algorithm="sha256"):
    h = hashlib.new(algorithm)
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def verify_original(path, expected):
    measured = digest(path)
    if measured != expected:
        raise ValueError("original SHA256 differs from CI133 witness: " + path.name)
    return measured


def acquire(path, url, algorithm, expected, limit=100 * 1024 * 1024):
    if path.exists() and digest(path, algorithm) == expected:
        return
    temp = path.with_suffix(path.suffix + ".part")
    # Only transient transport failures are retryable. Never retry a checksum
    # or size violation, substitute audio, or publish an incomplete download.
    for attempt in range(3):
        try:
            req = Request(url, headers={"User-Agent": "RGS-MasterLab-public-audio-qualification/1.0"})
            with urlopen(req, timeout=90) as src, temp.open("wb") as dst:
                total = 0
                while chunk := src.read(1024 * 1024):
                    total += len(chunk)
                    if total > limit:
                        raise ValueError("source exceeds bounded download")
                    dst.write(chunk)
            if digest(temp, algorithm) != expected:
                raise ValueError("upstream checksum mismatch: " + path.name)
            temp.replace(path)
            return
        except (URLError, TimeoutError, ConnectionError) as error:
            transient = not isinstance(error, HTTPError) or error.code in (408, 429, 500, 502, 503, 504)
            if not transient or attempt == 2:
                raise
            print(f"Transient corpus acquisition failure: {path.name}; attempt {attempt+1}/3: {error}",
                  flush=True)
        finally:
            temp.unlink(missing_ok=True)
        time.sleep(5 * (2 ** attempt))


def validate_wav_geometry(inp):
    if inp.getnchannels() != 2 or inp.getframerate() != RATE or inp.getsampwidth() not in (2, 3):
        raise ValueError("unexpected lossless WAV geometry")


def common_excerpt_frames(source_frames, reference_frames):
    """Use a shared real PCM prefix, never padding or repeating short music."""
    n = min(RATE * SECONDS, source_frames, reference_frames)
    if n < RATE * MIN_REFERENCE_GRADE_SECONDS:
        raise ValueError(f"insufficient common source duration: {n / RATE:.3f}s "
                         f"(source={source_frames / RATE:.3f}s, reference={reference_frames / RATE:.3f}s; "
                         f"minimum physical duration={MIN_REFERENCE_GRADE_SECONDS}s, native active support still required)")
    return n


def wav_excerpt(src, dest, offset=0, frames=None):
    n = RATE * SECONDS if frames is None else frames
    if n < 1 or n > RATE * SECONDS or offset < 0:
        raise ValueError("invalid bounded excerpt geometry")
    with wave.open(src, "rb") as inp:
        validate_wav_geometry(inp)
        if inp.getnframes() < offset + n:
            raise ValueError(f"source shorter than requested excerpt: "
                             f"{inp.getnframes() / RATE:.3f}s available")
        inp.setpos(offset)
        data = inp.readframes(n)
        width = inp.getsampwidth()
        if len(data) != n * 2 * width:
            raise ValueError("truncated source PCM")
    write_pcm(dest, data, width, n)


def write_pcm(dest, data, width, frames=None):
    n = RATE * SECONDS if frames is None else frames
    if not 0 < n <= RATE * SECONDS or len(data) != n * 2 * width:
        raise ValueError("wrong excerpt PCM size")
    with wave.open(str(dest), "wb") as out:
        out.setnchannels(2)
        out.setsampwidth(width)
        out.setframerate(RATE)
        out.writeframes(data)


def zip_wav(archive, basename):
    matches = [i for i in archive.infolist() if not i.is_dir() and Path(i.filename).name == basename]
    if len(matches) != 1 or matches[0].file_size > 64 * 1024 * 1024:
        raise ValueError("ambiguous or oversized AlbumDB member: " + basename)
    return archive.open(matches[0])


def prepare(cache, out, ffmpeg, selected=None):
    cache.mkdir(parents=True, exist_ok=True)
    out.mkdir(parents=True, exist_ok=True)
    sources, errors = {}, {}
    # Full masters are a separate same-album corpus, not synthetic extensions
    # of the short historical examples. Retain the CI135 rejection in the manifest.
    from l3_public_music_albumdb import prepare_masters
    if selected is not None:
        selected = frozenset(selected)
        known = set(BUCKLEY) | {"album_master_a", "album_master_b", "album_master_c", "album_master_d"}
        if not selected or not selected <= known:
            raise ValueError("invalid selected corpus sources")
    if selected is None or any(name.startswith("album_master_") for name in selected):
        album_sources, album_errors = prepare_masters(cache, out)
        sources.update(album_sources)
        errors.update(album_errors)
    for name, (filename, sha1, author_url) in BUCKLEY.items():
        if selected is not None and name not in selected:
            continue
        try:
            url = "https://commons.wikimedia.org/wiki/Special:FilePath/" + quote(filename.replace(" ", "_"), safe="")
            original = cache / (name + ".oga")
            acquire(original, url, "sha1", sha1)
            original_sha = verify_original(original, BUCKLEY_SHA256[name])
            # Decode the published Ogg FLAC, not the MP3/Vorbis transcode.
            # Fail rather than silently accepting a lossy substitute.
            probe = subprocess.run([ffmpeg, "-hide_banner", "-i", str(original)], capture_output=True, text=True)
            if not re.search(r"Audio:\s*flac\b", probe.stderr) or not re.search(r"Audio:.*\bstereo\b", probe.stderr):
                raise ValueError("not a stereo FLAC source: " + name)
            pcm = subprocess.run([ffmpeg, "-v", "error", "-nostdin", "-i", str(original), "-ss", "15",
                                  "-t", str(SECONDS), "-map", "0:a:0", "-ar", str(RATE), "-ac", "2",
                                  "-c:a", "pcm_s24le", "-f", "s24le", "pipe:1"],
                                 check=True, stdout=subprocess.PIPE).stdout
            target = out / (name + ".wav")
            write_pcm(target, pcm, 3)
            sources[name] = dict(creator="Scott Buckley", title=filename, source=author_url,
                                 license=LICENSE, original_url=url, upstream_sha1=sha1,
                                 original_sha256=original_sha, sha256=digest(target),
                                 excerpt_frames=RATE * SECONDS,
                                 changes=f"15–{15+SECONDS} second excerpt; FLAC decoded to stereo PCM24 at 44100 Hz; SRC if required")
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            errors[name] = str(error)
    return sources, errors


def extract_metrics(report):
    """Report only native fresh/selected scores; missing is not zero."""
    import math
    result = {}
    for line in report.splitlines():
        for marker in ("Canonical music proximity ", "Canonical music total "):
            if marker not in line:
                continue
            row = dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line.split(marker, 1)[1]))
            role = row.get("role")
            if role not in ("selected", "fresh"):
                continue
            key = row.get("domain", "total")
            value = float(row["raw_pct"])
            role_scores = result.setdefault(role, {})
            if key not in ("0", "1", "2", "3", "total") or key in role_scores:
                raise ValueError("unexpected or duplicate score coordinate")
            role_scores[key] = value if math.isfinite(value) else None
    return result


def fixed_support_evidence(report):
    """Retain coverage and binding availability even when no search ran.
    This is diagnostic only and never manufactures a valid result."""
    import math
    out = {"domains": {}, "bindings": {}}
    for line in report.splitlines():
        if "Canonical music proximity role=fixed " in line:
            row = dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line))
            value = float(row["coverage"])
            out["domains"][row["domain"]] = dict(coverage=value if math.isfinite(value) else None,
                                                    available=row["available"] == "1", reason=int(row["reason"]))
        elif "Canonical fixed support target_status=" in line:
            out["target_status"] = int(line.rsplit("target_status=", 1)[1])
        elif "Canonical fixed support binding=" in line:
            row = dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line))
            out["bindings"][row["binding"]] = dict(configured=int(row["configured"]),
                paired=int(row["paired"]), candidate=int(row["candidate"]), support_sum=float(row["support_sum"]))
    return out


def classify_native_failure(report, support):
    """Preserve native support rejection as a failed diagnostic, not a bad score."""
    phase = re.findall(r"Canonical music phase=(\d+) originals_ms=\d+ fixed_ms=\d+ search_ms=(\d+)", report)
    unavailable = [domain for domain, value in support.get("domains", {}).items()
                   if value["available"] is False]
    if (phase == [("2", "0")] and support.get("target_status") == 4 and unavailable
            and "Canonical music diagnostic unavailable; not a measured negative outcome" in report
            and "Canonical music result " not in report):
        return "native_support_unavailable"
    return "native_harness_failed"


def attest_configuration(report, idir_mode="standard"):
    """The recorded corpus policy is verified from native evidence,
    not merely inferred from environment variables sent to the harness."""
    def record(marker, prefix=""):
        lines = [line.split(marker, 1)[1] for line in report.splitlines() if marker in line]
        lines = [line for line in lines if line.startswith(prefix)]
        if len(lines) != 1:
            raise ValueError("missing or duplicate " + marker)
        return dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", lines[0]))

    policy = record("Canonical music policy ")
    expected_policy = ("bounded_input_gain_hypotheses", "standalone_role_coverage",
                       "finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain",
                       "fixed_headroom_gain_hypotheses", "joint_headroom_gain_hypothesis",
                       "reserve_second_pass", "robust_tonal_refit", "adaptive_dynamics", "tonal_geometry")
    if idir_mode not in ("standard", "coupled"):
        raise ValueError("unsupported public diagnostic IDIR mode")
    enabled = {"finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain"} if idir_mode == "coupled" else set()
    if any(policy.get(key) != str(int(key in enabled)) for key in expected_policy):
        raise ValueError("unexpected exploratory policy in public corpus arm")
    config = record("Canonical music configuration ")
    for key in ("global", "tonal", "dynamics", "stereo", "loudness"):
        if float(config[key]) != 1.0:
            raise ValueError("corpus Amount is not 100 percent: " + key)
    if float(config["ceiling_db_tp"]) != 0.0:
        raise ValueError("unexpected independent ceiling")
    begin = record("Canonical music begin ")
    expected = {"Fs": str(RATE), "slots": "6", "P2": "absent", "total_cap": "16",
                "seed_cap": "8", "refinement_cap": "7", "fresh_cap": "1",
                "complement_cap": "0", "repair_cap": "0", "tonal_gain_cap": "0"}
    if any(begin.get(k) != v for k, v in expected.items()):
        raise ValueError("unexpected native graph or search budget")
    # Configuration and terminal outcome intentionally share the native marker.
    concurrency = record("Canonical music concurrency ", "requested_seed_lanes=")
    if concurrency.get("requested_seed_lanes") != "1" or concurrency.get("dependent_idir_lanes") != "1":
        raise ValueError("corpus replay is not serial")
    return dict(amount=[1, 1, 1, 1, 1], independent_ceiling_db_tp=0.0,
                rate=RATE, slots=6, p2=False, total_cap=16, seed_cap=8,
                refinement_cap=7, fresh_cap=1, seed_lanes=1, idir_mode=idir_mode)


def attempt_accounting(report, config):
    """Reconcile the native attempt ledger independently of the outcome score."""
    result = [dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line.split("Canonical music result ", 1)[1]))
              for line in report.splitlines() if "Canonical music result " in line]
    if not result:
        return None
    if len(result) != 1:
        raise ValueError("ambiguous native attempt ledger")
    keys = ("seed_trials", "complement_trials", "repair_trials", "tonal_gain_trials",
            "idir_trials", "qualification_attempts", "fresh_attempts", "total_attempts")
    counts = {key: int(result[0][key]) for key in keys}
    if any(n < 0 for n in counts.values()):
        raise ValueError("negative native attempt count")
    if (counts["seed_trials"] > config["seed_cap"] or counts["idir_trials"] > config["refinement_cap"]
            or counts["fresh_attempts"] > config["fresh_cap"] or counts["total_attempts"] > config["total_cap"]
            or any(counts[key] for key in ("complement_trials", "repair_trials", "tonal_gain_trials"))):
        raise ValueError("native attempt phase exceeded isolated corpus budget")
    if (counts["qualification_attempts"] != counts["seed_trials"] + counts["idir_trials"]
            or counts["total_attempts"] != counts["qualification_attempts"] + counts["fresh_attempts"]):
        raise ValueError("native attempt phase counts do not reconcile")
    if result[0]["ready"] == "1" and counts["fresh_attempts"] != 1:
        raise ValueError("ready diagnostic lacks actual fresh attempt")
    return counts


def idir_execution_evidence(report):
    """Distinguish executed IDIR from proposed gain feedback.
    Counts describe measured work, never quality or new authorization."""
    def rows(marker):
        return [dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line.split(marker, 1)[1]))
                for line in report.splitlines() if marker in line]
    result = rows("Canonical music result ")
    if not result:
        return None
    if len(result) != 1:
        raise ValueError("ambiguous native search result for IDIR")
    expected = int(result[0]["idir_trials"])
    trials = rows("Canonical music IDIR trial ")
    if len(trials) != expected or {int(r["index"]) for r in trials} != set(range(expected)):
        raise ValueError("IDIR trial ledger does not match native attempt count")
    if any(r[k] not in ("0", "1") for r in trials
           for k in ("measured", "admissible", "accepted", "gain_coupled")):
        raise ValueError("invalid IDIR trial verdict")
    accepted = sum(r["accepted"] == "1" for r in trials)
    if any(r["accepted"] == "1" and (r["measured"] != "1" or r["admissible"] != "1") for r in trials):
        raise ValueError("unqualified IDIR acceptance")
    summaries = rows("Canonical music IDIR summary ")
    if expected and len(summaries) != 1:
        raise ValueError("missing or duplicate IDIR summary")
    if summaries and (len(summaries) != 1 or int(summaries[0]["accepted"]) != accepted):
        raise ValueError("IDIR accepted count mismatch")
    passes = int(summaries[0]["passes"]) if summaries else 0
    indices = [int(r["pass_index"]) for r in trials]
    if (summaries and (passes not in (1, 2) or int(summaries[0]["stop"]) not in (1, 2, 3))
            or indices != sorted(indices) or any(not 0 <= i < passes for i in indices)
            or any(r["gain_coupled"] == "1" and int(r["pass_index"]) != 1 for r in trials)):
        raise ValueError("invalid IDIR sweep or termination evidence")
    return dict(attempts=expected, accepted=accepted,
                measured=sum(r["measured"] == "1" for r in trials),
                gain_coupled=sum(r["gain_coupled"] == "1" for r in trials),
                gain_coupled_measured=sum(r["gain_coupled"] == "1" and r["measured"] == "1" for r in trials),
                passes=passes, pass_attempts=[indices.count(i) for i in range(passes)],
                stop=int(summaries[0]["stop"]) if summaries else None)


def idir_context_evidence(report):
    """Attest the starting active DSPs and eligibility, not hypothetical coupling."""
    import math
    def rows(marker):
        return [dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line.split(marker, 1)[1]))
                for line in report.splitlines() if marker in line]

    starts = rows("Canonical music IDIR start ")
    eligibility = rows("Canonical music IDIR eligibility ")
    trials = rows("Canonical music IDIR trial ")
    if not starts:
        if eligibility or trials:
            raise ValueError("IDIR evidence has no measured starting graph")
        return None
    if len(starts) != 1 or len(eligibility) > 1:
        raise ValueError("ambiguous IDIR context")
    start = starts[0]
    sha = start["sha256"]
    role = start["role"]
    winners = [r for r in rows("Canonical music winner graph ") if r.get("role") == role]
    if (role not in ("seed", "complement", "repair", "tonal_gain")
            or not re.fullmatch(r"[a-fA-F0-9]{64}", sha)
            or len(winners) != 1 or winners[0]["sha256"] != sha):
        raise ValueError("IDIR start identity differs from measured winner")
    active = int(start["active_mask"])
    gain = float(start["input_gain_db"])
    if not 0 <= active < 64 or not math.isfinite(gain):
        raise ValueError("invalid ordinary six-slot IDIR context")
    graphs = rows("Canonical music IDIR graph ")
    if (len(graphs) != len(trials)
            or [int(r["index"]) for r in graphs] != list(range(len(trials)))
            or graphs and graphs[0]["center"] != sha
            or any(not re.fullmatch(r"[a-fA-F0-9]{64}", r[k])
                   for r in graphs for k in ("center", "trial"))):
        raise ValueError("IDIR trial graph identity evidence does not reconcile")
    out = dict(start_role=role, start_sha256=sha, active_mask=active,
               input_gain_active=bool(active & 1), input_gain_stored_db=gain,
               other_active_slots=[i for i in range(1, 6) if active & (1 << i)],
               eligible_mask=None, coupled_proposed=None, coupled_dispatched=None)
    if eligibility:
        e = eligibility[0]
        mask, proposed, dispatched = (int(e[k]) for k in ("slot_mask", "coupled_proposed", "coupled_dispatched"))
        joint = sum(r["gain_coupled"] == "1" for r in trials)
        if (not 0 < mask < 64 or mask & ~active or not 0 <= dispatched <= proposed
                or proposed and not mask & 1 or joint > 4 * dispatched
                or any(not 0 <= int(r["slot"]) < 6 or not mask & (1 << int(r["slot"])) for r in trials)):
            raise ValueError("IDIR eligibility contradicts active graph or actual trials")
        out.update(eligible_mask=mask, coupled_proposed=proposed, coupled_dispatched=dispatched)
    elif trials:
        raise ValueError("missing IDIR trial eligibility")
    return out


def attest_outcome(report):
    """Distinguish a valid negative result from an incomplete diagnostic.
    The public corpus never authorizes Apply or a release quality claim.
    """
    if "Maximum amount of warnings exceeded" in report:
        raise ValueError("Qt diagnostic report truncated")
    if report.count("Canonical music completed: diagnostic only, live project unchanged") != 1:
        raise ValueError("missing or duplicate native completion attestation")
    if not re.search(r"PASS\s+:.*::nativeMeasuredWinnerUsesRealQtM12AndM13\(44k1\)", report):
        raise ValueError("native 44k1 QtTest row not passed")

    def rows(marker):
        return [dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line.split(marker, 1)[1]))
                for line in report.splitlines() if marker in line]

    def exactly_one(marker):
        found = rows(marker)
        if len(found) != 1:
            raise ValueError("missing or duplicate native " + marker)
        return found[0]

    # Fixed has its own explicit terminal evidence, not an imputed score.
    fixed_values = re.findall(r"Canonical music fixed already satisfies=([01])(?:\s|$)", report)
    if len(fixed_values) != 1:
        raise ValueError("invalid Fixed verdict")
    result_rows = rows("Canonical music result ")
    scores = extract_metrics(report)
    if not result_rows:
        if fixed_values[0] != "1" or scores:
            raise ValueError("missing search result")
        return dict(outcome="fixed_already_satisfies", scores={}, candidate_ready=False)
    if len(result_rows) != 1 or fixed_values[0] != "0":
        raise ValueError("ambiguous native search result")
    result = result_rows[0]
    if result.get("ready") not in ("0", "1") or result.get("cancelled") != "0":
        raise ValueError("invalid terminal search result")
    if result["ready"] == "0":
        return dict(outcome="no_qualified_candidate", scores={}, unqualified_observations=scores,
                    candidate_ready=False,
                    total_attempts=int(result["total_attempts"]))
    fresh = exactly_one("Canonical music fresh conformance ")
    if any(fresh.get(k) != "1" for k in ("context", "independent_ticket", "safety", "bindings", "proximity")):
        raise ValueError("ready candidate lacks independent conformance")
    graphs = rows("Canonical music winner graph ")
    relevant = [r for r in graphs if r.get("role") in ("selected", "fresh")]
    identities = {r["role"]: r["sha256"] for r in relevant}
    if len(relevant) != 2 or set(identities) != {"selected", "fresh"} or identities["selected"] != identities["fresh"]:
        raise ValueError("selected and fresh graph identities differ")
    if not re.fullmatch(r"[a-fA-F0-9]{64}", identities["fresh"]):
        raise ValueError("invalid qualified graph digest")
    if set(scores.get("fresh", {})) != {"0", "1", "2", "3", "total"}:
        raise ValueError("incomplete fresh score projection")
    domains = [scores["fresh"][str(i)] for i in range(4)]
    simultaneous_min = min(domains) if all(v is not None for v in domains) else None
    return dict(outcome="qualified_diagnostic_candidate", scores=scores, candidate_ready=True,
                candidate_sha256=identities["fresh"], total_attempts=int(result["total_attempts"]),
                minimum_four_domains_pct=simultaneous_min,
                all_four_above_50_pct=None if simultaneous_min is None else simultaneous_min > 50.0)


def pair_pcm_evidence(corpus, sources, source, reference):
    """Re-attest the exact WAV files immediately before native replay."""
    out = {}
    for name in (source, reference):
        path = corpus / (name + ".wav")
        recorded = sources[name]
        with wave.open(str(path), "rb") as inp:
            validate_wav_geometry(inp)
            frames = inp.getnframes()
            width = inp.getsampwidth()
        measured_sha = digest(path)
        if measured_sha != recorded["sha256"] or frames != recorded["excerpt_frames"]:
            raise ValueError("prepared WAV provenance mismatch: " + name)
        out[name] = dict(frames=frames, sample_width=width, sha256=measured_sha)
    a, b = out[source]["frames"], out[reference]["frames"]
    if a != b or common_excerpt_frames(a, b) != a:
        raise ValueError("paired WAVs do not share the declared physical duration")
    return dict(frames=a, seconds=a / RATE, rate=RATE, channels=2, inputs=out)


def run_cases(exe, corpus, reports, sources, acquisition_errors=None, decoder=None, *,
              idir_mode="standard", pairs=None):
    if idir_mode not in ("standard", "coupled"):
        raise ValueError("unsupported public diagnostic IDIR mode")
    pairs = PAIRS if pairs is None else tuple(pairs)
    if not pairs or len({p[0] for p in pairs}) != len(pairs):
        raise ValueError("empty or ambiguous corpus case selection")
    reports.mkdir(parents=True, exist_ok=True)
    exe_hash = digest(exe)
    manifest = dict(schema="rgsml.public-corpus/1", commit=os.environ.get("GITHUB_SHA"),
                    executable_sha256=exe_hash, rate=RATE, seconds=SECONDS, sources=sources,
                    duration_policy="shared physical prefix up to seconds; native active support required",
                    amount=[1, 1, 1, 1, 1], policy="Strict", diagnostic_only=True, idir_mode=idir_mode,
                    acquisition_errors=acquisition_errors or {}, decoder=decoder,
                    historical_exclusions=list(HISTORICAL_EXCLUSIONS), cases=[])
    for case, source, reference, category in pairs:
        record = dict(id=case, source=source, reference=reference, category=category)
        manifest["cases"].append(record)
        missing = [name for name in (source, reference) if name not in sources]
        if missing:
            record.update(harness_pass=False, outcome="acquisition_failed", missing_sources=missing,
                          scores={}, elapsed_seconds=0)
            (reports / "manifest.json").write_text(json.dumps(manifest, indent=2, allow_nan=False), encoding="utf-8")
            continue
        log = reports / (case + ".txt")
        env = os.environ.copy()
        env.update(RGSML_L3_BENCH_SOURCE_WAV=str(corpus / (source + ".wav")),
                   RGSML_L3_BENCH_REFERENCE_WAV=str(corpus / (reference + ".wav")),
                   RGSML_L3_E2E_RATE=str(RATE), QTEST_FUNCTION_TIMEOUT="4200000",
                   RGSML_AM_PAR_REPLAY_MODE="serial", RGSML_L3_DYNAMICS_ORDER_AB="0",
                   RGSML_L3_CANONICAL_MUSIC_DIAGNOSTIC="1", RGSML_L3_CANONICAL_LIVE_OWNER="0",
                   RGSML_L3_CANONICAL_VIEWMODEL="0", RGSML_L3_FULL_AMOUNT_CONTROL="1",
                   RGSML_L3_CORPUS_SUPPORT_TRACE="1",
                   RGSML_L3_CANONICAL_SEED_LANES="1", RGSML_L3_CANONICAL_GAIN_HYPOTHESES="0",
                   RGSML_L3_CANONICAL_HEADROOM_GAIN="0", RGSML_L3_CANONICAL_ROLE_COVERAGE="0",
                   RGSML_L3_CANONICAL_COMPLEMENTS="0", RGSML_L3_CANONICAL_IDIR_MODE=idir_mode,
                   RGSML_L3_CANONICAL_JOINT_HEADROOM="0", RGSML_L3_CANONICAL_PEAK_REPAIRS="0",
                   RGSML_L3_CANONICAL_PROTECTED_P2_OWNER="0", RGSML_L3_CANONICAL_VIEWMODEL_SMOKE="0",
                   RGSML_L3_ADAPTIVE_DYNAMICS="0", RGSML_L3_TONAL_GEOMETRY="0", RGSML_L3_CANONICAL_TONAL_REFIT="0")
        started = time.monotonic()
        try:
            record["pair_pcm"] = pair_pcm_evidence(corpus, sources, source, reference)
            # Never attest a stale report from a previous failed or interrupted run.
            log.unlink(missing_ok=True)
            run = subprocess.run([str(exe), "nativeMeasuredWinnerUsesRealQtM12AndM13:44k1",
                                  "-maxwarnings", "0", "-o", str(log) + ",txt"], env=env, timeout=4200)
            report = log.read_text(encoding="utf-8", errors="replace") if log.exists() else ""
            record["report_sha256"] = digest(log) if log.is_file() else None
            record["exit_code"] = run.returncode
            record["fixed_support"] = fixed_support_evidence(report)
            record["fixed_scores"] = fixed_scores(report)
            if run.returncode != 0:
                record["outcome"] = classify_native_failure(report, record["fixed_support"])
                raise ValueError("native harness exit " + str(run.returncode))
            config = attest_configuration(report, idir_mode)
            outcome = attest_outcome(report)
            record["attempt_accounting"] = attempt_accounting(report, config)
            record["idir"] = idir_execution_evidence(report)
            record["idir_context"] = idir_context_evidence(report)
            record["observed_endpoint"] = observed_endpoint(report)
            record["phase_timing"] = phase_timing(report)
            if record["observed_endpoint"] is not None:
                accounting = record["attempt_accounting"]
                if accounting is None or record["observed_endpoint"]["admissible"] > accounting["qualification_attempts"]:
                    raise ValueError("observed endpoint exceeds actual candidate ledger")
            if not 0 <= outcome.get("total_attempts", 0) <= config["total_cap"]:
                raise ValueError("native search exceeded declared corpus cap")
            record.update(harness_pass=True, verified_configuration=config, **outcome)
        except (OSError, EOFError, wave.Error, subprocess.TimeoutExpired, ValueError, KeyError) as error:
            record.update(harness_pass=False, error=str(error), scores={})
        record["elapsed_seconds"] = round(time.monotonic() - started, 3)
        (reports / "manifest.json").write_text(json.dumps(manifest, indent=2, allow_nan=False), encoding="utf-8")
    summary = summarize(manifest)
    (reports / "endpoints.json").write_text(json.dumps(summary, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(json.dumps(manifest, indent=2, allow_nan=False))
    return not manifest["acquisition_errors"] and all(c["harness_pass"] for c in manifest["cases"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, required=True)
    parser.add_argument("--corpus", type=Path, required=True)
    parser.add_argument("--reports", type=Path, required=True)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--endpoint-sweep", action="store_true",
                      help="six predeclared directional cases at the same bounded full Amount policy")
    parser.add_argument("--selected-pairs-only", action="store_true",
                        help="rerun only the diagnostic pairs selected for actual Product verification")
    parser.add_argument("--actual-product-case", action="append", default=[],
                        help="optional actual Apply/M13 replay for explicitly selected endpoint cases")
    mode.add_argument("--coupled-ab", action="store_true",
                        help="additional bounded, nonpublishing comparison on eligible standard pairs")
    args = parser.parse_args()
    if args.selected_pairs_only and not args.actual_product_case:
        parser.error("--selected-pairs-only requires explicit --actual-product-case")
    if args.actual_product_case and not args.endpoint_sweep:
        parser.error("--actual-product-case requires --endpoint-sweep")
    if len(set(args.actual_product_case)) != len(args.actual_product_case) or any(
            case not in {p[0] for p in ENDPOINT_PAIRS} for case in args.actual_product_case):
        parser.error("unknown or duplicate actual Product endpoint case")
    import shutil
    decoder_path = shutil.which(args.ffmpeg)
    if decoder_path is None:
        raise ValueError("configured FLAC decoder is unavailable")
    decoder_path = Path(decoder_path).resolve()
    version = subprocess.run([str(decoder_path), "-version"], check=True,
                             capture_output=True, text=True).stdout.splitlines()[0]
    decoder = dict(version=version, sha256=digest(decoder_path))
    sources, errors = prepare(args.cache.resolve(), args.corpus.resolve(), str(decoder_path))
    exe, corpus, reports = args.exe.resolve(), args.corpus.resolve(), args.reports.resolve()
    pairs = ENDPOINT_PAIRS if args.endpoint_sweep else PAIRS
    if args.selected_pairs_only:
        pairs = tuple(p for p in pairs if p[0] in args.actual_product_case)
    baseline_ok = run_cases(exe, corpus, reports, sources, errors, decoder, pairs=pairs)
    comparison_ok = True
    if args.coupled_ab:
        from l3_public_music_idir_ab import run_selected_comparison
        # The baseline manifest may contain independent successful cases even if
        # another acquisition failed. Keep its failure status and still diagnose them.
        comparison_ok = run_selected_comparison(exe, corpus, reports, sources, decoder)
    actual_ok = True
    if args.actual_product_case:
        from l3_product_music_endpoints import run_cases as run_actual
        manifest = json.loads((reports / "manifest.json").read_text(encoding="utf-8"))
        actual_ok = run_actual(exe, corpus, reports / "actual-product", manifest, args.actual_product_case)
    return 0 if baseline_ok and comparison_ok and actual_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
