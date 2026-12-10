<#
.SYNOPSIS
  Packages an Android build wired to one store (ONE store or Google Play) without hand-editing ini files.

.DESCRIPTION
  UBT (BILLING permission), every UPL and the runtime read Config/Android/AndroidEngine.ini, so that file
  decides which store the APK uses. This script:
    1. rewrites the managed sections of Config/Android/AndroidEngine.ini for the requested store
       ([OnlineSubsystem], [OnlineSubsystemONEstore], [OnlineSubsystemGooglePlay.Store]; everything else is kept),
       using Config/Android/AndroidEngine.<Store>.ini when the project has one (written by the editor's
       Store Profiles > Apply Store) or the templates next to this script otherwise,
    2. sets the DefaultEngine.ini flags that belong to one store only (the same ones the editor button flips):
       Android > Enable Google Play Support = True for Google Play / False for ONE store,
       Android > Package Name = -PackageName, or else the PackageName of the requested store's profile
       (ONE store settings > Store Profiles) when it is set (empty = unchanged),
    3. runs RunUAT BuildCookRun for Android with the arguments you pass through,
    4. checks the generated manifest (BILLING permission and ONE store <queries> belong to exactly one store),
    5. restores both ini files from the copies it made in Saved/StoreSwitch/ unless -KeepConfig is given.

  Google Play builds leave the ONE store plugin out completely (C++ modules, UPL, Java, SDK, settings):
  the editor target used for cooking is built first as usual, then the Android game target is built while the .uproject
  entry for OnlineSubsystemONEstore is temporarily "Enabled": false (UBT's -DisablePlugin is rejected for launcher-installed
  engines, whose game targets use the shared build environment), BuildCookRun then cooks/stages/packages without -build,
  the ONE store sections are taken out of the ini
  files for the duration of the run, Java helpers left in Intermediate/Android by earlier ONE store builds are deleted,
  and libUnreal.so is checked for ONE store identifiers afterwards. The .uproject entry for the plugin must be
  "Optional": true, and game modules must not depend on ONEstoreOnlineCommon unconditionally (see the integration guide).
  Pass -KeepONEstorePlugin to keep the plugin in a Google Play build (then it is only switched off by ini).

  ONE store builds leave the engine's OnlineSubsystemGooglePlay plugin out the same way (Google Play IAP C++ module and its UPL):
  the plugin is enabled by default on Android, so the .uproject gets "OnlineSubsystemGooglePlay" "Enabled": false for the whole
  run (build, cook and the packaged .uproject) and is restored afterwards. Pass -KeepGooglePlayPlugin to keep it (switched off by
  ini only). The Play Games / Play Services Auth libraries stay in every build: the engine's GameActivity.java imports them.
  If a run is killed before that (no finally block runs), the next run restores the copies first.

  -StoreProfile applies the whole store profile (package name, app name, icon, signing key and passwords, version, targetSdk) to
  this build only, like Build Test APK / Build Release AAB in the editor: the editor is built, the ONEstoreApplyStore commandlet
  returns the profile as -ini overrides and writes the icons and Config/UserEngine.ini (backed up to Intermediate/ONEstoreStoreBackup
  and restored when the run ends). With -distribution it also runs the release check first and stops on errors.

  The editor's Build buttons run this script with -NoEditorBuild (the running editor is already built; Live Coding blocks an editor
  build) and pass the profile as -ini overrides themselves.

  An app bundle build (bEnableBundle=True) writes <Project>...aab and ..._universal.apk, not <Project>...-arm64.apk. When an earlier
  APK build (often of the other store) left that APK in Binaries/Android, UAT takes it for this build's: it archives the old APK next
  to the .aab and writes the old APK's package name into the Install_/Uninstall_ scripts. So a bundle build deletes that APK and its
  Install_ script from Binaries/Android first. Pass -archive to an APK build whose APK you want to keep.

.EXAMPLE
  .\PackageForStore.ps1 -Store ONEstore -Project "C:\Proj\MyGame.uproject" -deploy -device=Android@SERIAL
  .\PackageForStore.ps1 -Store GooglePlay -Project "C:\Proj\MyGame.uproject" -ClientConfig Shipping -distribution -archive -archivedirectory=C:\Out
  .\PackageForStore.ps1 -Store GooglePlay -Project "C:\Proj\MyGame.uproject" -KeepONEstorePlugin
  .\PackageForStore.ps1 -Store ONEstore -Project "C:\Proj\MyGame.uproject" -StoreProfile -ClientConfig Shipping -distribution -archive -archivedirectory=C:\Out "-ini:Engine:[/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]:bEnableBundle=True"

.NOTES
  Parameters. A name has to be written in full (upper or lower case does not matter); -Name value and -Name:value both work.
    -Store ONEstore|GooglePlay      required. May be the first argument, without its name (PackageForStore.bat does that)
    -Project <path\to\X.uproject>   required. May be the second argument, without its name
    -EngineDir <folder>             engine to build with. Otherwise $env:UE_ENGINE_DIR, then the .uproject EngineAssociation
                                    (launcher install via registry)
    -ClientConfig <config>          Development (default), Shipping, ...
    -CookFlavor <flavor>            ASTC (default)
    -Maps <A+B>                     passed on as -map=A+B
    -PackageName <name>             Android package name for this build (see 2 above)
    -NoBuild                        runs BuildCookRun without -build
    -KeepConfig                     leaves the ini files switched to the store when the run ends (see 5 above)
    -KeepONEstorePlugin, -KeepGooglePlayPlugin, -NoEditorBuild, -StoreProfile   see above
  Anything else is appended to BuildCookRun as it is: -distribution, -archive, -deploy -device=..., and also -cook, -package,
  -client or -verbose (this script takes a name only when it is one of its own, written in full). A value that belongs to no
  parameter goes there too. A '--' separator in front of the BuildCookRun arguments is not needed and is dropped.
  The shell splits "-ini:Section:Key=Value" into "-ini" and the rest, and "-archivedirectory=C:\Out" at the drive letter; the
  script joins them back. -ini overrides are passed to UnrealBuildTool as well when the script builds the game target itself
  (Google Play).
#>
$ErrorActionPreference = 'Stop'

# The arguments below quote paths themselves ("`"$path`""), which is how Windows PowerShell 5.1 passes them. PowerShell 7.3+
# quotes .exe arguments on its own, so the quotes would be doubled ("\"C:\...\"") and UnrealEditor-Cmd would not find the
# project (it then idles instead of running the commandlet). Legacy keeps 5.1 behavior; the variable is ignored by 5.1.
$PSNativeCommandArgumentPassing = 'Legacy'

# Some shells set this, and then the AFS gradle task (cmd /c gradlew.bat) cannot find gradlew.bat in its own folder
Remove-Item Env:NoDefaultCurrentDirectoryInExePath -ErrorAction SilentlyContinue

# ---------------------------------------------------------------- arguments
# No param() block on purpose. PowerShell's own binding accepts any unambiguous beginning of a parameter name, so BuildCookRun's
# -cook was taken as -CookFlavor, -package as -PackageName and -client as -ClientConfig (each one swallowing the argument after
# it), and [CmdletBinding()] kept -verbose for itself. Here a name counts only when it is written in full; everything else goes
# to BuildCookRun. The parameters are described in .NOTES above.
$ValueNames = @('Store', 'Project', 'EngineDir', 'ClientConfig', 'CookFlavor', 'Maps', 'PackageName')
$SwitchNames = @('NoBuild', 'KeepConfig', 'KeepONEstorePlugin', 'KeepGooglePlayPlugin', 'NoEditorBuild', 'StoreProfile')
$Usage = "usage: PackageForStore.ps1 [-Store] <ONEstore|GooglePlay> [-Project] <path\to\Project.uproject> [-EngineDir <folder>]`n" +
    "       [-ClientConfig <config>] [-CookFlavor <flavor>] [-Maps <A+B>] [-PackageName <name>] [-NoBuild] [-KeepConfig]`n" +
    "       [-KeepONEstorePlugin] [-KeepGooglePlayPlugin] [-NoEditorBuild] [-StoreProfile] [BuildCookRun arguments]"
$given = @{}
$rest = New-Object System.Collections.Generic.List[object]
$raw = @($args)
for ($i = 0; $i -lt $raw.Count; $i++) {
    $token = $raw[$i]
    $next = if ($i + 1 -lt $raw.Count) { $raw[$i + 1] } else { $null }
    # "-Name", or "-Name:" when -Name:value is typed in a PowerShell session (powershell -File hands over "-Name" and the value)
    $name = if ($token -is [string] -and $token -match '^-([A-Za-z]+):?$') { $Matches[1] } else { $null }
    $valueName = $ValueNames | Where-Object { $_ -ieq $name }
    $switchName = $SwitchNames | Where-Object { $_ -ieq $name }
    if ($valueName) {
        if ($given.ContainsKey($valueName)) { throw "-$valueName is given twice.`n$Usage" }
        if ($i + 1 -ge $raw.Count -or ($next -is [string] -and $next.StartsWith('-'))) { throw "-$valueName needs a value.`n$Usage" }
        $given[$valueName] = [string]$next; $i++
    }
    elseif ($switchName) {
        # -Switch:$false arrives as the name and a boolean; Windows PowerShell -File hands over the text "$false" instead
        $given[$switchName] = $true
        if ($next -is [bool]) { $given[$switchName] = $next; $i++ }
        elseif ($next -is [string] -and $next -match '^\$(true|false)$') { $given[$switchName] = ($next -ieq '$true'); $i++ }
    }
    elseif ($token -is [string] -and $token -eq '--') { }   # separator in front of the BuildCookRun arguments
    else { $rest.Add($token) }
}

# The BuildCookRun arguments arrive split, in a way that depends on who started the script. Join them back:
#   powershell -File, pwsh -File    -ini:Engine:[Section]:Key=Value   ->  "-ini" and "Engine:[Section]:Key=Value"
#   pwsh -File                      -archivedirectory=C:\Out          ->  "-archivedirectory=C" and "\Out"
#   typed in a PowerShell session   -archivedirectory=C:\Out          ->  "-archivedirectory=C:" and "\Out" (any -name:value)
$joined = New-Object System.Collections.Generic.List[string]
for ($i = 0; $i -lt $rest.Count; $i++) {
    $token = [string]$rest[$i]
    $next = if ($i + 1 -lt $rest.Count) { [string]$rest[$i + 1] } else { $null }
    if ($token -ieq '-ini' -and $null -ne $next) { $joined.Add('-ini:' + $next); $i++ }
    elseif ($token -match '^-[^=\s]+=[A-Za-z]$' -and $null -ne $next -and $next -match '^[\\/]') { $joined.Add($token + ':' + $next); $i++ }
    elseif ($token -match '^-\S+:$' -and $null -ne $next) { $joined.Add($token + $next); $i++ }
    elseif ($token) { $joined.Add($token) }
}

# The store and the project may come without their names: the first values that do not start with "-"
foreach ($n in 'Store', 'Project') {
    if ($given.ContainsKey($n)) { continue }
    $at = -1
    for ($i = 0; $i -lt $joined.Count -and $at -lt 0; $i++) { if (-not $joined[$i].StartsWith('-')) { $at = $i } }
    if ($at -lt 0) { throw "-$n is missing.`n$Usage" }
    $given[$n] = $joined[$at]; $joined.RemoveAt($at)
}
if (@('ONEstore', 'GooglePlay') -notcontains $given['Store']) { throw "-Store has to be ONEstore or GooglePlay, not '$($given['Store'])'.`n$Usage" }
if (-not $given['Project']) { throw "-Project is empty.`n$Usage" }

$Store = [string]$given['Store']; $Project = [string]$given['Project']; $EngineDir = [string]$given['EngineDir']
$ClientConfig = if ($given.ContainsKey('ClientConfig')) { [string]$given['ClientConfig'] } else { 'Development' }
$CookFlavor = if ($given.ContainsKey('CookFlavor')) { [string]$given['CookFlavor'] } else { 'ASTC' }
$Maps = [string]$given['Maps']; $PackageName = [string]$given['PackageName']
$NoBuild = [bool]$given['NoBuild']; $KeepConfig = [bool]$given['KeepConfig']; $NoEditorBuild = [bool]$given['NoEditorBuild']
$KeepONEstorePlugin = [bool]$given['KeepONEstorePlugin']; $KeepGooglePlayPlugin = [bool]$given['KeepGooglePlayPlugin']
$StoreProfile = [bool]$given['StoreProfile']

# "-archivedirectory=C:\My Projects\Out" reaches the script without its quotes and would be passed on wrapped as a whole
# ("-archivedirectory=C:\My Projects\Out"), which UAT misreads (it archived to "C" and failed). Quote only the value instead
for ($i = 0; $i -lt $joined.Count; $i++) {
    if ($joined[$i] -match '^(-[^=\s"]+=)([^"].*\s.*)$') { $joined[$i] = $Matches[1] + '"' + $Matches[2] + '"' }
}
$UatArgs = $joined.ToArray()
$ManagedPrefix = '; [ONEstore StoreSwitch]'
$ManagedSections = @('onlinesubsystem', 'onlinesubsystemonestore', 'onlinesubsystemgoogleplay.store')

function Resolve-EngineDir {
    param([string]$Explicit, [string]$ProjectPath)
    if ($Explicit) { return (Resolve-Path $Explicit).Path }
    if ($env:UE_ENGINE_DIR) { return $env:UE_ENGINE_DIR }
    $assoc = (Get-Content $ProjectPath -Raw | ConvertFrom-Json).EngineAssociation
    if ($assoc -match '^\d+\.\d+$') {
        $key = "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$assoc"
        if (Test-Path $key) {
            $dir = (Get-ItemProperty $key).InstalledDirectory
            if ($dir) { return (Join-Path $dir 'Engine') }
        }
        $fallback = "C:\Program Files\Epic Games\UE_$assoc\Engine"
        if (Test-Path $fallback) { return $fallback }
    }
    elseif ($assoc) {
        # Source build registered under HKCU ... Builds: {GUID} = <root>
        $key = 'HKCU:\Software\Epic Games\Unreal Engine\Builds'
        if (Test-Path $key) {
            $root = (Get-ItemProperty $key).$assoc
            if ($root) { return (Join-Path $root 'Engine') }
        }
    }
    throw "Could not locate the engine. Pass -EngineDir or set UE_ENGINE_DIR."
}

function Strip-ManagedContent {
    param([string]$Text)
    if (-not $Text) { return '' }
    $kept = New-Object System.Collections.Generic.List[string]
    $inManaged = $false
    foreach ($line in ($Text -replace "`r`n", "`n") -split "`n") {
        if ($line.StartsWith($ManagedPrefix)) { continue }
        $t = $line.Trim()
        if ($t.Length -ge 2 -and $t[0] -eq '[' -and $t[-1] -eq ']') {
            $inManaged = $ManagedSections -contains $t.Substring(1, $t.Length - 2).Trim().ToLowerInvariant()
            if ($inManaged) { continue }
        }
        if (-not $inManaged) { $kept.Add($line) }
    }
    while ($kept.Count -gt 0 -and [string]::IsNullOrWhiteSpace($kept[$kept.Count - 1])) { $kept.RemoveAt($kept.Count - 1) }
    if ($kept.Count -eq 0) { return '' }
    return (($kept -join "`n") + "`n`n")
}

function Set-IniValue {
    # Returns $Text with Key=Value set inside [Section] (section/key appended when missing). Keeps the file's newline style.
    param([string]$Text, [string]$Section, [string]$Key, [string]$Value)
    $nl = if ($Text -match "`r`n") { "`r`n" } else { "`n" }
    $lines = New-Object System.Collections.Generic.List[string]
    if ($Text) { foreach ($l in (($Text -replace "`r`n", "`n") -split "`n")) { $lines.Add($l) } }
    while ($lines.Count -gt 0 -and [string]::IsNullOrWhiteSpace($lines[$lines.Count - 1])) { $lines.RemoveAt($lines.Count - 1) }
    $start = -1; $end = $lines.Count
    for ($i = 0; $i -lt $lines.Count; $i++) {
        $t = $lines[$i].Trim()
        if ($t.Length -ge 2 -and $t[0] -eq '[' -and $t[-1] -eq ']') {
            if ($start -ge 0) { $end = $i; break }
            if ($t.Substring(1, $t.Length - 2).Trim() -ieq $Section) { $start = $i }
        }
    }
    if ($start -lt 0) {
        if ($lines.Count -gt 0) { $lines.Add('') }
        $lines.Add("[$Section]"); $lines.Add("$Key=$Value")
    } else {
        $found = $false
        for ($i = $start + 1; $i -lt $end; $i++) {
            if ($lines[$i] -match ('^\s*' + [regex]::Escape($Key) + '\s*=')) { $lines[$i] = "$Key=$Value"; $found = $true; break }
        }
        if (-not $found) {
            $ins = $end
            while ($ins - 1 -gt $start -and [string]::IsNullOrWhiteSpace($lines[$ins - 1])) { $ins-- }
            $lines.Insert($ins, "$Key=$Value")
        }
    }
    return (($lines -join $nl) + $nl)
}

function Get-IniValue {
    # Returns the value of Key inside [Section], or $null.
    param([string]$Text, [string]$Section, [string]$Key)
    if (-not $Text) { return $null }
    $in = $false
    foreach ($l in (($Text -replace "`r`n", "`n") -split "`n")) {
        $t = $l.Trim()
        if ($t.Length -ge 2 -and $t[0] -eq '[' -and $t[-1] -eq ']') { $in = ($t.Substring(1, $t.Length - 2).Trim() -ieq $Section); continue }
        if ($in -and $t -match ('^' + [regex]::Escape($Key) + '\s*=\s*(.*)$')) { return $Matches[1].Trim().Trim('"') }
    }
    return $null
}

function Remove-IniSection {
    # Returns $Text without [Section] and its keys (and without comment lines directly above it that belong to it).
    param([string]$Text, [string]$Section)
    if (-not $Text) { return $Text }
    $nl = if ($Text -match "`r`n") { "`r`n" } else { "`n" }
    $kept = New-Object System.Collections.Generic.List[string]
    $skip = $false
    foreach ($l in (($Text -replace "`r`n", "`n") -split "`n")) {
        $t = $l.Trim()
        if ($t.Length -ge 2 -and $t[0] -eq '[' -and $t[-1] -eq ']') { $skip = ($t.Substring(1, $t.Length - 2).Trim() -ieq $Section) }
        if (-not $skip) { $kept.Add($l) }
    }
    return ($kept -join $nl)
}

$PluginName = 'OnlineSubsystemONEstore'
$GooglePlayPluginName = 'OnlineSubsystemGooglePlay'
$ONEstoreSettingsSection = '/Script/ONEstoreOnlineCommon.ONEstoreRuntimeSettings'

# DefaultEngine.ini flags that only make sense for one store (mirrors FONEstoreAndroidStoreSwitcher::SwitchTo).
$DefaultEngineEdits = @{
    ONEstore   = @(
        @{ Section = '/Script/AndroidRuntimeSettings.AndroidRuntimeSettings'; Key = 'bEnableGooglePlaySupport'; Value = 'False' })
    GooglePlay = @(
        @{ Section = '/Script/AndroidRuntimeSettings.AndroidRuntimeSettings'; Key = 'bEnableGooglePlaySupport'; Value = 'True' })
}

# ---------------------------------------------------------------- resolve paths
$ProjectPath = (Resolve-Path $Project).Path
$ProjectDir = Split-Path $ProjectPath -Parent
$Engine = Resolve-EngineDir -Explicit $EngineDir -ProjectPath $ProjectPath
$RunUAT = Join-Path $Engine 'Build\BatchFiles\RunUAT.bat'
if (-not (Test-Path $RunUAT)) { throw "RunUAT.bat not found under $Engine" }

$AndroidConfigDir = Join-Path $ProjectDir 'Config\Android'
$IniPath = Join-Path $AndroidConfigDir 'AndroidEngine.ini'
$Variant = Join-Path $AndroidConfigDir "AndroidEngine.$Store.ini"
if (-not (Test-Path $Variant)) { $Variant = Join-Path $PSScriptRoot "Templates\AndroidEngine.$Store.ini" }
if (-not (Test-Path $Variant)) { throw "No variant ini for $Store (looked in $AndroidConfigDir and $PSScriptRoot\Templates)" }

Write-Host "== PackageForStore: $Store" -ForegroundColor Cyan
Write-Host "   project : $ProjectPath"
Write-Host "   engine  : $Engine"
Write-Host "   variant : $Variant"

# ---------------------------------------------------------------- store profile (-StoreProfile)
$Targets = Get-ChildItem (Join-Path $ProjectDir 'Source') -Filter '*.Target.cs' | ForEach-Object {
    $t = Get-Content $_.FullName -Raw
    if ($t -match 'class\s+(\w+)Target\s*:\s*TargetRules' ) {
        $name = $Matches[1]
        if ($t -match 'TargetType\.Editor') { [pscustomobject]@{ Name = $name; Type = 'Editor' } }
        elseif ($t -match 'TargetType\.Game') { [pscustomobject]@{ Name = $name; Type = 'Game' } }
    }
}
$EditorTarget = ($Targets | Where-Object Type -eq 'Editor' | Select-Object -First 1).Name
$GameTarget = ($Targets | Where-Object Type -eq 'Game' | Select-Object -First 1).Name
$BuildBat = Join-Path $Engine 'Build\BatchFiles\Build.bat'
$EditorBuilt = $false

function Copy-FileWithRetry {
    # git, an IDE or a virus scanner can hold a project file for a moment (git status maps files while it hashes them).
    # Without the retry a restore stops halfway and leaves the store variant in the project.
    param([string]$Source, [string]$Destination)
    for ($try = 1; ; $try++) {
        try { Copy-Item $Source $Destination -Force; return }
        catch {
            if ($try -ge 20) { throw }
            Start-Sleep -Milliseconds 500
        }
    }
}

# Files the ONEstoreApplyStore commandlet changes for one build (mirrors FONEstoreStoreApplier::BackupLocalFiles)
$ProfileBackupDir = Join-Path $ProjectDir 'Intermediate\ONEstoreStoreBackup'
$ProfileFiles = @('Config\UserEngine.ini') + (@('drawable', 'drawable-ldpi', 'drawable-mdpi', 'drawable-hdpi', 'drawable-xhdpi', 'drawable-xxhdpi', 'drawable-xxxhdpi') | ForEach-Object { "Build\Android\res\$_\icon.png" })
function Restore-ProfileFiles {
    if (-not (Test-Path (Join-Path $ProfileBackupDir 'complete'))) { return }
    foreach ($f in $ProfileFiles) {
        $backup = Join-Path $ProfileBackupDir $f
        $target = Join-Path $ProjectDir $f
        if (Test-Path $backup) { Copy-FileWithRetry $backup $target } else { Remove-Item $target -Force -ErrorAction SilentlyContinue }
    }
    Remove-Item $ProfileBackupDir -Recurse -Force
    Write-Host '   Config/UserEngine.ini and Build/Android/res icons restored (store profile)'
}
if ($StoreProfile) {
    # Left behind by a run that was killed
    Restore-ProfileFiles
    if (-not $NoEditorBuild) {
        if (-not $EditorTarget) { throw "Could not find the Editor *.Target.cs under Source/" }
        Write-Host "   UBT $EditorTarget Win64 Development (for the ONEstoreApplyStore commandlet)" -ForegroundColor DarkGray
        & $BuildBat $EditorTarget Win64 Development "-Project=$ProjectPath" -WaitMutex
        if ($LASTEXITCODE -ne 0) { throw "Editor build failed ($LASTEXITCODE). Close the editor if it is running, or pass -NoEditorBuild." }
        $EditorBuilt = $true
    }
    $argsFile = Join-Path $ProjectDir 'Intermediate\ONEstoreStoreArgs.txt'
    Remove-Item $argsFile -Force -ErrorAction SilentlyContinue
    $editorCmd = Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
    $cmdletArgs = @("`"$ProjectPath`"", '-run=ONEstoreApplyStore', "-Store=$Store", "-ArgsFile=`"$argsFile`"", '-unattended', '-nopause', '-nosplash', '-nullrhi', '-utf8output')
    if ($UatArgs -contains '-distribution') { $cmdletArgs += '-Check' }
    Write-Host "   ONEstoreApplyStore -Store=$Store$(if ($cmdletArgs -contains '-Check') { ' -Check' })" -ForegroundColor DarkGray
    & $editorCmd @cmdletArgs | Where-Object { $_ -match 'LogONEstoreApplyStore' } | ForEach-Object { Write-Host "   $_" }
    if ($LASTEXITCODE -ne 0) { Restore-ProfileFiles; throw "Store profile or release check failed - see the LogONEstoreApplyStore lines above" }
    $profileArgs = @((Get-Content $argsFile -Raw).Trim() -split '\s+' | Where-Object { $_ })
    $UatArgs = @($UatArgs) + $profileArgs
}

# ---------------------------------------------------------------- Google Play: leave the ONE store plugin out
$ExcludeONEstore = ($Store -eq 'GooglePlay') -and -not $KeepONEstorePlugin
if ($ExcludeONEstore) {
    if ($NoBuild) {
        throw "-NoBuild cannot be used for a Google Play build: leaving the ONE store plugin out needs a C++ build of the game target. Drop -NoBuild, or pass -KeepONEstorePlugin to keep the plugin (switched off by ini only)."
    }
    $uprojectJson = Get-Content $ProjectPath -Raw | ConvertFrom-Json
    $ref = $uprojectJson.Plugins | Where-Object { $_.Name -eq $PluginName } | Select-Object -First 1
    if ($ref -and -not $ref.Optional) {
        throw "The .uproject entry for $PluginName must have `"Optional`": true, otherwise a Google Play build without the plugin fails to start (the packaged .uproject still lists it). Add it, or pass -KeepONEstorePlugin."
    }
    # Earlier ONE store builds copied Java helpers into the incremental gradle project; with the plugin left out its UPL
    # does not run to remove them, and javac would fail without the ONE store SDK.
    $intermediateAndroid = Join-Path $ProjectDir 'Intermediate\Android'
    if (Test-Path $intermediateAndroid) {
        Get-ChildItem $intermediateAndroid -Recurse -File -Include 'ONEstoreStoreHelper.java', 'ONEstoreLicenseHelper.java' -ErrorAction SilentlyContinue |
            ForEach-Object { Remove-Item $_.FullName -Force; Write-Host "   removed stale $($_.Name) ($($_.Directory.Name))" -ForegroundColor DarkGray }
    }
    Write-Host "   ONE store plugin left out of this build ($PluginName off in the .uproject while the Android game target builds)"
}

# ---------------------------------------------------------------- ONE store: leave the Google Play plugin out
$ExcludeGooglePlay = ($Store -eq 'ONEstore') -and -not $KeepGooglePlayPlugin
if ($ExcludeGooglePlay -and $NoBuild) {
    Write-Warning "-NoBuild: the existing libUnreal.so is packaged as built; it may still contain the $GooglePlayPluginName module (unused - the packaged .uproject has it disabled)"
}

function Get-UprojectWithoutGooglePlay {
    # Returns the .uproject text with OnlineSubsystemGooglePlay disabled (the entry is changed, or added at the top of "Plugins").
    param([string]$Text)
    $enabled = '("Name"\s*:\s*"' + $GooglePlayPluginName + '"\s*,\s*"Enabled"\s*:\s*)true'
    if ($Text -match $enabled) { return ($Text -replace $enabled, '${1}false') }
    if ($Text -match ('"Name"\s*:\s*"' + $GooglePlayPluginName + '"')) {
        if ($Text -match ('"Name"\s*:\s*"' + $GooglePlayPluginName + '"\s*,\s*"Enabled"\s*:\s*false')) { return $Text }
        throw "The .uproject lists $GooglePlayPluginName in a form this script cannot change. Set its `"Enabled`" to false by hand for ONE store builds, or pass -KeepGooglePlayPlugin."
    }
    $nl = if ($Text -match "`r`n") { "`r`n" } else { "`n" }
    if ($Text -match '"Plugins"\s*:\s*\[\s*\]') {
        return ($Text -replace '("Plugins"\s*:\s*)\[\s*\]', ('${1}[ { "Name": "' + $GooglePlayPluginName + '", "Enabled": false } ]'))
    }
    $entry = '${1}' + $nl + "`t`t{" + $nl + "`t`t`t`"Name`": `"$GooglePlayPluginName`"," + $nl + "`t`t`t`"Enabled`": false" + $nl + "`t`t},"
    if ($Text -match '"Plugins"\s*:\s*\[') { return ([regex]'("Plugins"\s*:\s*\[)').Replace($Text, $entry, 1) }
    throw "The .uproject has no `"Plugins`" list. Add { `"Name`": `"$GooglePlayPluginName`", `"Enabled`": false } for ONE store builds, or pass -KeepGooglePlayPlugin."
}

# ---------------------------------------------------------------- swap config
$Utf8 = New-Object System.Text.UTF8Encoding($false)

function Write-TextFile {
    # git, an IDE or a virus scanner can hold a project file for a moment. Without the retry the run would stop halfway
    # (the copies in Saved/StoreSwitch are restored by the next run).
    param([string]$Path, [string]$Text)
    for ($try = 1; ; $try++) {
        try { [System.IO.File]::WriteAllText($Path, $Text, $Utf8); return }
        catch {
            if ($try -ge 10) { throw }
            Start-Sleep -Milliseconds 500
        }
    }
}
$DefaultEngineIni = Join-Path $ProjectDir 'Config\DefaultEngine.ini'
$BackupDir = Join-Path $ProjectDir 'Saved\StoreSwitch'
$IniBackup = Join-Path $BackupDir 'AndroidEngine.ini.bak'
$IniMissingMarker = Join-Path $BackupDir 'AndroidEngine.ini.missing'
$DefaultEngineBackup = Join-Path $BackupDir 'DefaultEngine.ini.bak'
$UprojectBackup = Join-Path $BackupDir 'uproject.bak'

function Restore-Backups {
    # Puts the original files back from Saved/StoreSwitch and removes the copies. Safe to call when nothing is there.
    if (Test-Path $IniBackup) { Copy-FileWithRetry $IniBackup $IniPath; Remove-Item $IniBackup -Force }
    elseif (Test-Path $IniMissingMarker) { Remove-Item $IniPath -Force -ErrorAction SilentlyContinue; Remove-Item $IniMissingMarker -Force }
    if (Test-Path $DefaultEngineBackup) { Copy-FileWithRetry $DefaultEngineBackup $DefaultEngineIni; Remove-Item $DefaultEngineBackup -Force }
    if (Test-Path $UprojectBackup) { Copy-FileWithRetry $UprojectBackup $ProjectPath; Remove-Item $UprojectBackup -Force }
    if ((Test-Path $BackupDir) -and -not (Get-ChildItem $BackupDir -Force | Select-Object -First 1)) { Remove-Item $BackupDir -Force }
}

function Remove-StaleApk {
    # See "An app bundle build" in the description above. UAT (AndroidPlatform.Automation.cs) reads the package name from
    # Binaries/Android/<Target>[-Android-<Config>]-<arch>.apk when that file exists and from packageInfo.txt, which every build
    # writes, only when it does not; it also archives and deploys that APK. A bundle build never writes the file, so one that is
    # there belongs to an earlier build.
    param([string[]]$BuildArgs)
    if ($BuildArgs -contains '-skippackage') { return }   # nothing is packaged in this run, so nothing is replaced either
    # bEnableBundle as UAT will read it: the project's ini files (a later one wins; only this key is looked at), then -ini overrides
    $section = '/Script/AndroidRuntimeSettings.AndroidRuntimeSettings'
    $bundle = $null
    foreach ($ini in 'Config\DefaultEngine.ini', 'Config\Android\AndroidEngine.ini', 'Config\UserEngine.ini') {
        $path = Join-Path $ProjectDir $ini
        if (-not (Test-Path -LiteralPath $path)) { continue }
        $value = Get-IniValue -Text (Get-Content -LiteralPath $path -Raw) -Section $section -Key 'bEnableBundle'
        if ($null -ne $value) { $bundle = $value }
    }
    foreach ($a in $BuildArgs) {
        if ($a -match ('^-ini:Engine:.*' + [regex]::Escape("[$section]") + ':bEnableBundle=([^,\s"]+)')) { $bundle = $Matches[1] }
    }
    if ($bundle -notmatch '^(true|1)$') { return }

    $binaries = Join-Path $ProjectDir 'Binaries\Android'
    $config = if ($ClientConfig -ieq 'Development') { '' } else { "-Android-$ClientConfig" }
    # The APK is named after the game target, which usually is the project name (both are looked for)
    $names = @($GameTarget, [System.IO.Path]::GetFileNameWithoutExtension($ProjectPath)) | Where-Object { $_ } | Select-Object -Unique
    foreach ($name in $names) {
        foreach ($arch in 'arm64', 'x64') {
            foreach ($apk in @(Get-ChildItem -LiteralPath $binaries -File -Filter "$name$config-$arch.apk" -ErrorAction SilentlyContinue)) {
                Remove-Item -LiteralPath $apk.FullName -Force
                Remove-Item -LiteralPath (Join-Path $binaries "Install_$($apk.BaseName).bat") -Force -ErrorAction SilentlyContinue
                Write-Host "   removed stale Binaries/Android/$($apk.Name) (left by an earlier APK build; this build makes an app bundle)" -ForegroundColor DarkGray
            }
        }
    }
}

if ((Test-Path $IniBackup) -or (Test-Path $IniMissingMarker) -or (Test-Path $DefaultEngineBackup) -or (Test-Path $UprojectBackup)) {
    Write-Warning "A previous PackageForStore run was interrupted - restoring its ini copies from $BackupDir first"
    Restore-Backups
}

New-Item -ItemType Directory -Force -Path $AndroidConfigDir, $BackupDir | Out-Null
if (Test-Path $IniPath) { Copy-Item $IniPath $IniBackup -Force; $Original = Get-Content $IniPath -Raw }
else { New-Item -ItemType File -Path $IniMissingMarker -Force | Out-Null; $Original = $null }
$VariantText = Get-Content $Variant -Raw
if ($ExcludeONEstore) { $VariantText = Remove-IniSection -Text $VariantText -Section $PluginName }   # nothing reads it without the plugin
$NewText = (Strip-ManagedContent $Original) + $VariantText
Write-TextFile $IniPath $NewText
Write-Host "   Config/Android/AndroidEngine.ini -> $Store"

if (Test-Path $DefaultEngineIni) { Copy-Item $DefaultEngineIni $DefaultEngineBackup -Force; $DefaultEngineText = Get-Content $DefaultEngineIni -Raw }
else { $DefaultEngineText = '' }
foreach ($e in $DefaultEngineEdits[$Store]) {
    $DefaultEngineText = Set-IniValue -Text $DefaultEngineText -Section $e.Section -Key $e.Key -Value $e.Value
    Write-Host "   Config/DefaultEngine.ini [$($e.Section)] $($e.Key)=$($e.Value)"
}
# Per-store package name: -PackageName wins, then a PackageName -ini override (-StoreProfile, editor Build buttons), else the
# PackageName of the store's profile in the ONE store settings (read before a Google Play build removes that section).
$TargetPackage = $PackageName
if (-not $TargetPackage) {
    $override = $UatArgs | Where-Object { $_ -match '^-ini:Engine:\[/Script/AndroidRuntimeSettings\.AndroidRuntimeSettings\]:PackageName=(.+)$' } | Select-Object -Last 1
    if ($override -and $override -match 'PackageName=(.+)$') { $TargetPackage = $Matches[1] }
}
if (-not $TargetPackage) {
    $profileText = Get-IniValue -Text $DefaultEngineText -Section $ONEstoreSettingsSection -Key "$($Store)Profile"
    if ($profileText -and $profileText -match 'PackageName="?([^",)]+)') { $TargetPackage = $Matches[1] }
}
if ($TargetPackage) {
    $DefaultEngineText = Set-IniValue -Text $DefaultEngineText -Section '/Script/AndroidRuntimeSettings.AndroidRuntimeSettings' -Key 'PackageName' -Value $TargetPackage
    Write-Host "   Config/DefaultEngine.ini [/Script/AndroidRuntimeSettings.AndroidRuntimeSettings] PackageName=$TargetPackage"
}
if ($ExcludeONEstore) {
    $DefaultEngineText = Remove-IniSection -Text $DefaultEngineText -Section $ONEstoreSettingsSection
    Write-Host "   Config/DefaultEngine.ini [$ONEstoreSettingsSection] left out of this build"
}
Write-TextFile $DefaultEngineIni $DefaultEngineText
if ($ExcludeGooglePlay) {
    # For the whole run: UBT leaves the module out, and the cooked/staged .uproject has the plugin off so the game does not look for it
    Copy-Item $ProjectPath $UprojectBackup -Force
    Write-TextFile $ProjectPath (Get-UprojectWithoutGooglePlay (Get-Content $ProjectPath -Raw))
    Write-Host "   Google Play plugin left out of this build ($GooglePlayPluginName off in the .uproject for the run)"
}
Write-Host "   originals copied to $BackupDir (restored when the run ends)" -ForegroundColor DarkGray

$exit = 1
try {
    # ---------------------------------------------------------------- build
    $args = @(
        'BuildCookRun',
        "-project=`"$ProjectPath`"",
        '-platform=Android',
        "-cookflavor=$CookFlavor",
        "-clientconfig=$ClientConfig",
        '-cook', '-stage', '-package', '-pak',
        '-nop4', '-unattended', '-utf8output'
    )
    if (-not $NoBuild) { $args += '-build' }
    if ($Maps) { $args += "-map=$Maps" }
    $passThrough = @($UatArgs | Where-Object { $_ -and $_ -ne '--' })
    $args += $passThrough

    # Before anything is built. A failure here (a file in use) must not stop the build
    try { Remove-StaleApk $passThrough }
    catch { Write-Warning "Could not remove a stale APK from Binaries/Android, so the archive may get it and its package name: $($_.Exception.Message)" }

    if ($ExcludeONEstore) {
        # UBT accepts -DisablePlugin only for monolithic game targets, and BuildCookRun -build would pass -ubtargs to the
        # editor target it builds for cooking as well. Build both targets here, then let BuildCookRun cook/stage/package.
        if (-not $EditorTarget -or -not $GameTarget) { throw "Could not find the Game and Editor *.Target.cs files under Source/" }
        if (-not $NoEditorBuild -and -not $EditorBuilt) {
            Write-Host "   UBT $EditorTarget Win64 Development (editor used for cooking)" -ForegroundColor DarkGray
            & $BuildBat $EditorTarget Win64 Development "-Project=$ProjectPath" -WaitMutex
            if ($LASTEXITCODE -ne 0) { $exit = $LASTEXITCODE; throw "Editor build failed ($exit)" }
        }
        # Turn the plugin off in the .uproject only while the Android game target builds (editor and cook keep it on).
        Copy-Item $ProjectPath $UprojectBackup -Force
        $uprojectText = Get-Content $ProjectPath -Raw
        $pattern = '("Name"\s*:\s*"' + $PluginName + '"\s*,\s*"Enabled"\s*:\s*)true'
        if ($uprojectText -notmatch $pattern) { throw "Could not find `"Name`": `"$PluginName`", `"Enabled`": true in $ProjectPath" }
        Write-TextFile $ProjectPath ($uprojectText -replace $pattern, '${1}false')
        try {
            # The -ini overrides (store profile, AAB settings) must reach this UBT run too, as they do through BuildCookRun -build
            $ubtIni = @($passThrough | Where-Object { $_ -like '-ini:*' })
            Write-Host "   UBT $GameTarget Android $ClientConfig ($PluginName disabled)" -ForegroundColor DarkGray
            & $BuildBat $GameTarget Android $ClientConfig "-Project=$ProjectPath" -WaitMutex @ubtIni
            $gameBuildExit = $LASTEXITCODE
        }
        finally {
            Copy-FileWithRetry $UprojectBackup $ProjectPath; Remove-Item $UprojectBackup -Force
        }
        if ($gameBuildExit -ne 0) { $exit = $gameBuildExit; throw "Android game build without $PluginName failed ($exit)" }
        $args = @($args | Where-Object { $_ -ne '-build' })
    }

    Write-Host "   RunUAT $($args -join ' ')" -ForegroundColor DarkGray
    & $RunUAT @args
    $exit = $LASTEXITCODE

    # ---------------------------------------------------------------- verify manifest
    $manifest = Get-ChildItem -Path (Join-Path $ProjectDir 'Intermediate\Android') -Recurse -Filter 'AndroidManifest.xml' -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match 'gradle\\app\\src\\main' } | Select-Object -First 1
    if ($manifest) {
        $m = Get-Content $manifest.FullName -Raw
        $hasBilling = $m -match 'com\.android\.vending\.BILLING'
        $hasOneStore = $m -match 'com\.onestore\.ipc\.iap\.IapService\.ACTION'
        if ($Store -eq 'ONEstore') {
            if ($hasBilling) { Write-Warning 'Manifest still contains com.android.vending.BILLING' } else { Write-Host '   manifest: no BILLING permission (ok)' -ForegroundColor Green }
            if ($hasOneStore) { Write-Host '   manifest: ONE store <queries> present (ok)' -ForegroundColor Green } else { Write-Warning 'Manifest lacks the ONE store IapService query - is [OnlineSubsystemONEstore] bEnabled=true?' }
        } else {
            if ($hasBilling) { Write-Host '   manifest: BILLING permission present (ok)' -ForegroundColor Green } else { Write-Warning 'Manifest lacks com.android.vending.BILLING - Google Play IAP is off' }
            if ($hasOneStore) { Write-Warning 'Manifest still contains the ONE store IapService query - is [OnlineSubsystemONEstore] bEnabled=false?' } else { Write-Host '   manifest: no ONE store <queries> (ok)' -ForegroundColor Green }
        }
    }

    # ---------------------------------------------------------------- verify package name
    if ($TargetPackage) {
        $props = Get-ChildItem -Path (Join-Path $ProjectDir 'Intermediate\Android') -Recurse -Filter 'gradle.properties' -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -match 'gradle\\gradle\.properties$' } | Select-Object -First 1
        if ($props) {
            $built = Get-IniValue -Text ("[x]`n" + (Get-Content $props.FullName -Raw)) -Section 'x' -Key 'PACKAGE_NAME'
            if ($built -eq $TargetPackage) { Write-Host "   package: $built (ok)" -ForegroundColor Green }
            else { Write-Warning "Built package name is '$built', expected '$TargetPackage'" }
        }
    }

    # ---------------------------------------------------------------- verify native library (the other store's plugin left out)
    $otherStore = $null
    if ($ExcludeONEstore) { $otherStore = @{ Name = 'ONE store'; Ids = @('OnlineSubsystemONEstore', 'ONEstoreStoreHelper', 'ONEstoreLicenseHelper', 'ONEstoreRuntimeSettings', 'com.gaa.sdk') } }
    # Not the plugin name for Google Play: the engine's own AndroidJNI.cpp reads [OnlineSubsystemGooglePlay.Store]
    elseif ($ExcludeGooglePlay -and -not $NoBuild) { $otherStore = @{ Name = 'Google Play'; Ids = @('GooglePlayStoreHelper', 'GooglePlayGamesWrapper') } }
    if ($otherStore -and $exit -eq 0) {
        $so = Get-ChildItem -Path (Join-Path $ProjectDir 'Intermediate\Android') -Recurse -Filter 'libUnreal.so' -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -match 'jniLibs' } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if ($so) {
            # Identifiers appear as 8-bit (JNI class names) or UTF-16 (TEXT() literals) strings
            $text = [System.Text.Encoding]::GetEncoding(28591).GetString([System.IO.File]::ReadAllBytes($so.FullName))
            $found = @($otherStore.Ids | Where-Object { $text.Contains($_) -or $text.Contains((($_.ToCharArray() | ForEach-Object { "$_`0" }) -join '')) })
            if ($found) { Write-Warning "libUnreal.so still contains $($otherStore.Name) identifiers: $($found -join ', ')" }
            else { Write-Host "   libUnreal.so: no $($otherStore.Name) code (ok)" -ForegroundColor Green }
        }
    }
}
finally {
    if ($StoreProfile) { Restore-ProfileFiles }
    if (-not $KeepConfig) {
        Restore-Backups
        Write-Host '   Config/Android/AndroidEngine.ini and Config/DefaultEngine.ini restored'
    } else {
        # The .uproject change (Google Play plugin left out) is for this run only, even with -KeepConfig
        if (Test-Path $UprojectBackup) { Copy-FileWithRetry $UprojectBackup $ProjectPath }
        Remove-Item $BackupDir -Recurse -Force -ErrorAction SilentlyContinue
        Write-Host "   Config/Android/AndroidEngine.ini and Config/DefaultEngine.ini left at $Store (-KeepConfig)"
    }
}

if ($exit -ne 0) { Write-Error "BuildCookRun failed with exit code $exit" }
exit $exit
