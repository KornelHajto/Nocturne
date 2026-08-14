/*
 * YARA Rule Pack — Nocturne Suspicious Pattern Rules
 * Cryptographic and encoding patterns commonly used by malware
 */

rule Base64_Executable_Header
{
    meta:
        description = "Detects base64-encoded ELF/PE executables"
        author = "Nocturne"
        severity = "medium"
    strings:
        $b64_elf = "f2Vm" ascii nocase
        $b64_mz = "TVoB" ascii nocase
        $b64_pe = "TVqQ" ascii nocase
        $decode_shell = "base64 -d" ascii
        $decode_python = "b64decode" ascii
    condition:
        any of them
}

rule PowerShell_Obfuscation
{
    meta:
        description = "Obfuscated PowerShell commands"
        author = "Nocturne"
        severity = "high"
    strings:
        $ps_invoke = "Invoke-Expression" ascii nocase
        $ps_encoded = "-EncodedCommand" ascii nocase
        $ps_download = "DownloadString" ascii nocase
        $ps_bypass = "ExecutionPolicy Bypass" ascii nocase
        $ps_hidden = "-WindowStyle Hidden" ascii nocase
        $ps_com = "New-Object -ComObject" ascii nocase
    condition:
        (2 of them)
}

rule XOR_Encoding_Loop
{
    meta:
        description = "XOR encoding loops used for payload obfuscation"
        author = "Nocturne"
        severity = "medium"
    strings:
        $xor_loop_c = /for\s*\([^)]*\)\s*\{[^}]*\^=/
        $xor_loop_py = /for\s+\w+\s+in\s+range\(\w+\)\s*:.*\^=/
        $xor_key = "XOR" ascii
        $rot13 = "ROT13" ascii
    condition:
        any of them
}

rule Crypto_Keys_Strings
{
    meta:
        description = "Hardcoded cryptographic keys and algorithms"
        author = "Nocturne"
        severity = "medium"
    strings:
        $rsa_key = "BEGIN RSA PRIVATE KEY" ascii
        $dsa_key = "BEGIN DSA PRIVATE KEY" ascii
        $ec_key = "BEGIN EC PRIVATE KEY" ascii
        $aes_str = "AES-256" ascii
        $des_str = "DESede" ascii
        $rc4_str = "RC4" ascii
        $blowfish = "Blowfish" ascii
    condition:
        any of them
}

rule Anti_Analysis_Techniques
{
    meta:
        description = "Detects anti-analysis and sandbox evasion strings"
        author = "Nocturne"
        severity = "high"
    strings:
        $check_vm_vmware = "VMware" ascii nocase
        $check_vm_vbox = "VBoxGuest" ascii
        $check_vm_sandboxie = "SbieDll" ascii
        $check_debug = "IsDebuggerPresent" ascii
        $check_remote = "GetTickCount" ascii
        $timing = "QueryPerformanceCounter" ascii
        $check_domain = "WORKGROUP" ascii
        $sleep_evasion = "NtDelayExecution" ascii
    condition:
        (3 of them)
}

rule Registry_Persistence
{
    meta:
        description = "Registry persistence mechanisms"
        author = "Nocturne"
        severity = "medium"
    strings:
        $reg_run = "Software\\Microsoft\\Windows\\CurrentVersion\\Run" ascii
        $reg_runonce = "Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce" ascii
        $reg_services = "System\\CurrentControlSet\\Services" ascii
        $reg_winlogon = "Winlogon\\Shell" ascii
        $reg_scheduled = "Software\\Microsoft\\Windows NT\\CurrentVersion\\Schedule" ascii
    condition:
        any of them
}
