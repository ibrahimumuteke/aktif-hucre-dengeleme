# analiz.ps1 - Deney kayitlarini ozetler (form Bolum 2.4 ve 2.7)
# Ornek: .\analiz.ps1 -Klasor .\deneyler
# Bobin degeri dosya adindan okunur: adinda "47uH" gecmiyorsa 100 uH kabul edilir.
#   kayip = E_ust + E_alt (hucrelerden cikan net enerji)      verim = alinan / verilen x 100
#   kazanc = (E_pasif - E_aktif) / E_pasif x 100              s = kok(toplam (x - xort)^2 / (n - 1))
param([Parameter(Mandatory)][string]$Klasor)
$c = [Globalization.CultureInfo]::InvariantCulture
function Say($x) { [double]::Parse($x, $c) }
function Ozet($v) {
  $v = @($v | Where-Object { $null -ne $_ }); if (-not $v.Count) { return $null }
  $o = ($v | Measure-Object -Average).Average
  $s = $null; if ($v.Count -gt 1) { $t = 0; foreach ($x in $v) { $t += ($x - $o) * ($x - $o) }; $s = [Math]::Sqrt($t / ($v.Count - 1)) }
  [pscustomobject]@{ Ort = $o; S = $s }
}
function Yaz($o, $b) { if (-not $o) { '-' } elseif ($null -eq $o.S) { $o.Ort.ToString($b, $c) } else { $o.Ort.ToString($b, $c) + ' +- ' + $o.S.ToString($b, $c) } }

$deney = foreach ($f in Get-ChildItem $Klasor -Filter *.csv | Where-Object Name -ne 'ozet.csv') {
  $r = @(Import-Csv $f.FullName); $d = @($r | Where-Object durum -eq 'DENGELEME')
  if (-not $d.Count) { Write-Warning "$($f.Name): dengeleme kaydi yok, atlandi"; continue }
  $son = $r[-1]
  if ($son.durum -ne 'DURDURMA' -or [Math]::Abs((Say $son.fark_mV)) -gt 30) { Write-Warning "$($f.Name): deney 30 mV esiginde tamamlanmamis ($($son.durum)), atlandi"; continue }
  $f0 = Say $d[0].fark_mV; $eu = (Say $son.E_ust_mJ) / 1000; $ea = (Say $son.E_alt_mJ) / 1000
  $ver = if ($f0 -gt 0) { $eu } else { $ea }; $al = if ($f0 -gt 0) { -$ea } else { -$eu }
  $t = $r | ForEach-Object { Say $_.sicaklik_C } | Measure-Object -Maximum
  [pscustomobject]@{
    Dosya = $f.Name; Mod = $son.mod; Fark = (50, 100, 200 | Sort-Object { [Math]::Abs($_ - [Math]::Abs($f0)) })[0]
    Yon = if ($f0 -gt 0) { 'ust>alt' } else { 'alt>ust' }; kHz = $(if ($son.mod -eq 'AKTIF') { $son.frekans_kHz } else { '-' })
    Bobin = $(if ($son.mod -ne 'AKTIF') { '-' } elseif ($f.Name -match '47uH') { '47uH' } else { '100uH' })
    Sure = (Say $son.sure_ms) / 1000; Kayip = $eu + $ea; Verim = $(if ($son.mod -eq 'AKTIF' -and $ver -gt 0) { 100 * $al / $ver } else { $null })
    Isinma = $t.Maximum - (Say $r[0].sicaklik_C); SonFark = [Math]::Abs((Say $son.fark_mV))
  }
}
if (-not $deney) { throw 'Tamamlanmis deney bulunamadi.' }
$ozet = foreach ($g in $deney | Group-Object Mod, Fark, Yon, kHz, Bobin) {
  $x = $g.Group[0]; $kz = $null
  if ($x.Mod -eq 'AKTIF') {
    $p = Ozet (@($deney | Where-Object { $_.Mod -eq 'PASIF' -and $_.Fark -eq $x.Fark -and $_.Yon -eq $x.Yon }).Kayip)
    if ($p -and $p.Ort -gt 0) { $kz = 100 * ($p.Ort - (Ozet $g.Group.Kayip).Ort) / $p.Ort }
  }
  if ($g.Count -lt 3) { Write-Warning "$($g.Name): $($g.Count) tekrar var, en az 3 gerekli" }
  [pscustomobject]@{
    Mod = $x.Mod; Fark_mV = $x.Fark; Yon = $x.Yon; kHz = $x.kHz; Bobin = $x.Bobin; n = $g.Count
    Sure_s = Yaz (Ozet $g.Group.Sure) '0.0'; Kayip_J = Yaz (Ozet $g.Group.Kayip) '0.00'; Verim_yuzde = Yaz (Ozet $g.Group.Verim) '0.0'
    Isinma_C = Yaz (Ozet $g.Group.Isinma) '0.0'; SonFark_mV = Yaz (Ozet $g.Group.SonFark) '0.0'
    Kazanc_yuzde = $(if ($null -ne $kz) { $kz.ToString('0.0', $c) } else { '-' })
  }
}
$ozet = $ozet | Sort-Object Fark_mV, Yon, Mod, kHz, Bobin
$ozet | Export-Csv (Join-Path $Klasor 'ozet.csv') -NoTypeInformation -Encoding UTF8 -Delimiter ';'
$ozet
