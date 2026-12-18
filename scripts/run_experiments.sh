#!/bin/sh
# 5 deneyi sirayla (her biri 60 sn) calistirir ve terminal ciktilarini results/ altina yazar.
# Ornek yapilandirma tum senkronizasyon loglariyla (sessiz mod olmadan) kaydedilir.
cd "$(dirname "$0")/.." || exit 1
make || exit 1
mkdir -p results
./prodcons configs/ornek.txt > results/cikti_ornek_tam.txt
for cfg in configs/deney*.txt; do
    echo "=== $cfg ==="
    ./prodcons "$cfg" -q | tee "results/cikti_$(basename "$cfg" .txt).txt"
done
