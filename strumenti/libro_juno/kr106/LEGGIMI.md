# Dati del KR-106 (solo dati, niente codice)

Copiati il 17/12/2026 da github.com/kayrockscreenprinting/ultramaster_kr106 (GPL-3.0), commit bc15cae,
cartella `tools/`:
- `juno60_group1.csv`: dump del nastro di un Juno-60 vero, 56 suoni di fabbrica (byte 0-255 della CPU).
- `juno60_patch_data.csv`: gli stessi suoni dal manuale (valori 0-10); da qui solo l'ottava (N/U/D).

Li converte `../nastro_a_json.py` -> `../fabbrica_nastro.json` (stesse regole di `tools/juno60_tape_to_kr106.py`
del KR-106, riscritte).
