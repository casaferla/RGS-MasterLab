[CmdletBinding()]
param([string]$ReportDirectory,[switch]$SelfTest)
$ErrorActionPreference='Stop'
function Read-CandidateReport([string[]]$Lines) {
    $status=@($Lines | Select-String 'AH_LOCAL_CANDIDATE_STATUS=(OBSERVED|UNAVAILABLE)\s*$')
    $dry=@($Lines | Select-String 'AH_LOCAL_CANDIDATE_DRY_PASS raw_unchanged=1 prepared_unchanged=1 installed=0 played=0\s*$')
    $packets=@($Lines | Select-String 'AH_LOCAL_CANDIDATE_EVIDENCE\s+(\{.*\})\s*$')
    if ($status.Count -ne 1 -or $dry.Count -ne 1) { throw 'Missing or duplicate dry evidence status' }
    $kind=$status[0].Matches[0].Groups[1].Value
    if ($kind -eq 'UNAVAILABLE') {
        if ($packets.Count -ne 0) { throw 'Unavailable endpoint emitted a packet' }
        return [pscustomobject]@{status=$kind; packet=$null}
    }
    if ($packets.Count -ne 1) { throw 'Missing or duplicate candidate packet' }
    $packet=$packets[0].Matches[0].Groups[1].Value | ConvertFrom-Json
    if ($packet.schema -cne 'AH_NATIVE_CANDIDATE_EVIDENCE_V1' -or
        $packet.scope -cne 'software_observation_only' -or
        $packet.physical_protection_verified -isnot [bool] -or $packet.physical_protection_verified -or
        $packet.audition_authorized -isnot [bool] -or $packet.audition_authorized -or
        $packet.pcm_installed -isnot [bool] -or $packet.pcm_installed -or
        $packet.mode -cne 'finite' -or $packet.native_rate_hz -ne 48000 -or $packet.channels -ne 2 -or
        $packet.endpoint_sha256 -cnotmatch '^[0-9a-f]{64}$' -or
        $packet.last_installation -cne '0' -or $packet.common_gain -le 0 -or $packet.common_gain -gt 1) {
        throw 'Candidate packet scope or format mismatch'
    }
    foreach ($arm in @($packet.A_without_intervention,$packet.B_with_intervention)) {
        if ($arm.native_sha256 -cnotmatch '^[0-9a-f]{64}$' -or $arm.projected_sha256 -cnotmatch '^[0-9a-f]{64}$' -or
            $null -eq $arm.native_sample_peak -or $null -eq $arm.projected_sample_peak -or
            $arm.native_sample_peak -lt 0 -or $arm.projected_sample_peak -lt 0 -or $arm.projected_sample_peak -gt 1) {
            throw 'Invalid arm evidence'
        }
    }
    return [pscustomobject]@{status=$kind;packet=$packet}
}
