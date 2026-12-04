param([Parameter(Mandatory=$true)][string]$ServerName)
$ErrorActionPreference = 'Stop'
if ($ServerName -notmatch '^[a-zA-Z0-9.-]+$') { throw 'Usa solamente el dominio, sin https:// ni rutas.' }
$tcp = [System.Net.Sockets.TcpClient]::new($ServerName,443)
$tls = [System.Net.Security.SslStream]::new($tcp.GetStream(),$false)
try {
    # Uses normal Windows certificate/hostname validation. Never bypass validation.
    $tls.AuthenticateAsClient($ServerName)
    $leaf = [System.Security.Cryptography.X509Certificates.X509Certificate2]::new($tls.RemoteCertificate)
    $chain = [System.Security.Cryptography.X509Certificates.X509Chain]::new()
    if (-not $chain.Build($leaf)) { throw 'No se pudo validar la cadena del servidor.' }
    $rootCert = $chain.ChainElements[$chain.ChainElements.Count-1].Certificate
    $base64 = [Convert]::ToBase64String($rootCert.RawData,[Base64FormattingOptions]::InsertLineBreaks)
    $pem = "-----BEGIN CERTIFICATE-----`n$base64`n-----END CERTIFICATE-----`n"
    $destination = Join-Path $PSScriptRoot '..\firmware\esp32\ca.pem'
    [IO.File]::WriteAllText($destination,$pem,[Text.Encoding]::ASCII)
    Write-Output "CA verificada guardada en firmware/esp32/ca.pem. Emisor: $($rootCert.Subject)"
} finally { $tls.Dispose(); $tcp.Dispose() }
