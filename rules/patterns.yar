/*
 * YARA Rule Pack — Nocturne Network Indicator Rules
 * Network C2 communication patterns and IOCs
 */

rule C2_Indicator_HTTP
{
    meta:
        description = "HTTP-based command and control indicators"
        author = "Nocturne"
        severity = "high"
    strings:
        $http_post = "POST /" ascii
        $http_get_cmd = "GET /cmd" ascii nocase
        $http_beacon = "/beacon" ascii nocase
        $http_callback = "/callback" ascii nocase
        $http_check = "/check" ascii nocase
        $ua_bot = "User-Agent:" ascii
        $exfil_post = "Content-Type: application/octet-stream" ascii
    condition:
        (3 of them)
}

rule C2_Indicator_DNS
{
    meta:
        description = "DNS-based command and control patterns"
        author = "Nocturne"
        severity = "high"
    strings:
        $dns_query = "DnsQuery" ascii
        $dns_resolve = "getaddrinfo" ascii
        $dns_lookup = "gethostbyname" ascii
        $domain_gen = /([a-z0-9]{10,}\.)+[a-z]{2,}/ ascii nocase
        $subdomain = "subdomain" ascii nocase
    condition:
        (2 of them)
}

rule CryptoMining_Indicators
{
    meta:
        description = "Cryptocurrency mining indicators"
        author = "Nocturne"
        severity = "high"
    strings:
        $stratum = "stratum+tcp://" ascii
        $stratum_ssl = "stratum+ssl://" ascii
        $xmr = "xmr" ascii nocase
        $monero = "monero" ascii nocase
        $mining = "mining" ascii nocase
        $pool = "pool.minexmr" ascii nocase
        $nicehash = "nicehash" ascii nocase
        $coinhive = "coinhive" ascii nocase
    condition:
        (2 of them)
}

rule Ransomware_Indicators
{
    meta:
        description = "Ransomware behavioral indicators"
        author = "Nocturne"
        severity = "critical"
    strings:
        $btc = "bitcoin" ascii nocase
        $wallet = "wallet" ascii nocase
        $decrypt = "decrypt" ascii nocase
        $ransom = "ransom" ascii nocase
        $pay = "payment" ascii nocase
        $onion = ".onion" ascii
        $tor = "tor2web" ascii
        $encrypt_note = "readme.txt" ascii nocase
        $crypto_note = "HOW_TO_DECRYPT" ascii
    condition:
        (3 of them)
}

rule Data_Exfiltration
{
    meta:
        description = "Data exfiltration patterns"
        author = "Nocturne"
        severity = "high"
    strings:
        $smtp = "smtp" ascii nocase
        $ftp_put = "STOR" ascii
        $scp = "scp" ascii nocase
        $upload = "upload" ascii nocase
        $s3 = "s3.amazonaws.com" ascii
        $gcloud = "storage.googleapis.com" ascii
        $azure_blob = "blob.core.windows.net" ascii
        $dropbox = "dropbox.com" ascii nocase
        $mega = "mega.nz" ascii nocase
    condition:
        (2 of them)
}

rule Keylogger_Strings
{
    meta:
        description = "Keylogger and input capture indicators"
        author = "Nocturne"
        severity = "high"
    strings:
        $get_async = "GetAsyncKeyState" ascii
        $get_key = "GetKeyboardState" ascii
        $get_fore = "GetForegroundWindow" ascii
        $set_hook = "SetWindowsHookEx" ascii
        $clipboard = "GetClipboardData" ascii
        $screen_cap = "BitBlt" ascii
    condition:
        (2 of them)
}
