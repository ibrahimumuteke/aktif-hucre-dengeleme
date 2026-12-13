# kayit.ps1 - Karttan gelen deney verisini CSV dosyasina kaydeder.
# Ornek: .\kayit.ps1 -Port COM5 -Dosya aktif_200mV_100uH_1.csv -Mod A -Frekans 25
# Once mod ve frekans secilir, sonra deney baslatilir. Dengeleme bitince ya da Ctrl+C ile durur.
param(
  [Parameter(Mandatory)][string]$Port,
  [Parameter(Mandatory)][string]$Dosya,
  [ValidateSet('A','P')][string]$Mod = 'A',
  [ValidateSet(25,50)][int]$Frekans = 25
)
if (Test-Path $Dosya) { throw "$Dosya zaten var; uzerine yazilmadi." }
$s = New-Object IO.Ports.SerialPort $Port, 115200, 'None', 8, 'One'
$s.NewLine = "`n"; $s.ReadTimeout = 3000
$s.Open()
$w = New-Object IO.StreamWriter ([IO.Path]::GetFullPath((Join-Path (Get-Location).Path $Dosya))), $false, (New-Object Text.UTF8Encoding $false)
try {
  foreach ($k in 'R', $Mod, "F$Frekans", 'B') { $s.Write("$k`n"); Start-Sleep -Milliseconds 300 }
  $basladi = $false; $baslik = $false; $bekleme = 0
  while ($true) {
    try { $l = $s.ReadLine().Trim() } catch [TimeoutException] { Write-Warning 'Karttan veri gelmiyor.'; continue }
    if (-not $l) { continue }
    Write-Host $l
    if ($l -match 'REDDEDILDI|bulunamadi') { Write-Warning 'Kart komutu kabul etmedi, deney baslamadi.'; break }
    if ($l.StartsWith('#')) { continue }
    if ($l.StartsWith('zaman_ms')) { if (-not $baslik) { $w.WriteLine($l); $baslik = $true }; continue }
    if (-not $baslik) { continue }
    $w.WriteLine($l); $w.Flush()
    $durum = $l.Split(',')[1]
    if ($durum -eq 'DENGELEME') { $basladi = $true }
    if ($durum -eq 'HATA') { Write-Warning "Kart hata durumuna gecti: $($l.Split(',')[-1])"; break }
    if ($basladi -and $durum -eq 'DURDURMA') { Write-Host 'Dengeleme tamamlandi.'; break }
    if (-not $basladi -and $durum -eq 'BEKLEME' -and ++$bekleme -eq 5) { Write-Warning 'Fark 30 mV altinda; dengeleme baslamiyor.' }
  }
}
finally {
  if ($s.IsOpen) { $s.Write("D`n"); Start-Sleep -Milliseconds 200; $s.Close() }
  $w.Close()
  Write-Host "Kaydedildi: $Dosya"
}
