// suoni.h - i 64 suoni di fabbrica: 8 banchi da 8 (numeri 11-88, banco e suono come sul pannello). Portabile.
//
// Ogni suono e' una riga di NUM_PARAMETRI valori nell'ordine della tabella PARAMETRI (parametri.h): cosi' la
// tabella si legge come un foglio dei suoni e un valore in piu' o in meno non compila (static_assert).
// Banchi 1-7 (11-78): i 56 suoni di fabbrica del Juno-60 dal "Juno-60 Patch Book" (posizioni dei cursori
// lette sui disegni, 0-10 -> 0-127; decisione dell'utente, 17/12/2026: il libro e' giusto). Le posizioni sono
// la stessa scala delle registrazioni del Juno-60 vero (resource/juno60_registrazioni, riferimento delle curve).
// Correzioni (18/12/2026, utente: "correggi tutto"): dove libro e manuale Roland distano piu' di 0,6 tacche
// vale il manuale; interruttori e chorus diversi li decide il nastro di un Juno-60 vero. 71 cursori in 40
// suoni (es. 12 STRINGS 2: il libro lo disegna con FREQ 5, RES 6, D 4, R 8,6 invece di 7 / 0 / 0 / 4,5).
// Ottava (18/12/2026): con la stessa regola, 19 suoni erano all'ottava sbagliata (es. 13 STRINGS 3 a 4' invece
// di 8'); manuale e nastro concordano su tutti e 19.
// Generati: strumenti/libro_juno/leggi_libro.py -> fabbrica_libro.json -> correggi_dal_manuale.py ->
// fabbrica_corretta.json (elenco in correzioni_manuale.md) -> strumenti/json_a_suoni.cpp (import dell'emulatore).
// Inviluppo del filtro = quello del volume (il Juno ne ha uno solo); niente velocity, glide, unisono.
// Banco 8 (81-88): suoni nostri, scelti a orecchio.
// Ultima colonna: ENV LINK (1 = un solo inviluppo come il Juno; 0 nei suoni nostri che usano due inviluppi diversi).
//
// Promemoria delle scale (0-127):
//   curve del Juno-60 come il KR-106: attacco (fino a 1,0) 1 ms - 3 s (32 ~ 30 ms, 64 ~ 220 ms, 90 ~ 0,9 s);
//   decadimento/rilascio fino a -40 dB 16 ms - 44 s (32 ~ 0,3 s, 64 ~ 3 s, 90 ~ 12 s); taglio (Juno-60 misurato)
//   63 Hz a 32, 1,29 kHz a 64, tutto aperto oltre ~90
//   Selettori: FORMA 0 SEGA 1 QUADRA 2 IMPULSO 3 TRIANGOLO 4 SENO 5 SEGA+IMPULSO
//   6 NO; PWM 0 FISSA 1 LFO 2 INVILUPPO; OTTAVA 0 16' 1 8' 2 4'; LFO 0 TRIANGOLO 1 QUADRA 2 SEGA 3 CASUALE;
//   UNISONO 0-3 = 1 2 4 8 voci; CHORUS 0 NO 1 I 2 II 3 I+II.
#pragma once
#include <stddef.h>
#include "voce.h"
#include "chorus.h"
#include "parametri.h"

constexpr int NUM_BANCHI = 8, SUONI_PER_BANCO = 8, NUM_SUONI = NUM_BANCHI * SUONI_PER_BANCO;
constexpr int LUNGO_NOME = 10;				// caratteri del nome di un suono
constexpr int SUONO_INIZIALE = 0;			// all'accensione: 11

static const char* const NOMI_BANCHI[NUM_BANCHI] = {
	"STRINGS/ORG", "KEYBOARDS", "BASS/PLUCKED", "ORCHESTRA", "SYNTH/REEDS", "SPACE/FX", "PERCUSSION", "PSYNTH" };	// in inglese come il display

struct RigaSuono { const char* nome; uint8_t v[NUM_PARAMETRI]; };

template <size_t N> constexpr RigaSuono riga(const char* nome, const int (&v)[N])
{
	static_assert(N == NUM_PARAMETRI, "una riga dei suoni deve avere un valore per ogni parametro");
	RigaSuono r{ nome, {} };
	for (size_t i = 0; i < N; i++) r.v[i] = (uint8_t)v[i];
	return r;
}

static constexpr RigaSuono SUONI_FABBRICA[NUM_SUONI] = {
//                    oscillatore                         | filtri                              | inv. filtro    | inv. volume            | LFO           | modo        | ENV LINK
//                    FOR LAR PWM SUB RUM OTT GLI LIV      | PA TAG RIS INV POL LFO TAS VEL    | A   D   S   R  | A   D   S   R  VEL VCA | F VEL RIT VIB | UNI DES CHO | LNK TRG
	// banco 1
	riga("STRINGS 1",  {  0,  0,  1,  0,  0,  1,  0, 65,  0, 90,  0,  0,  0,  0,127,  0, 52,  0,126, 58, 52,  0,126, 58,  0,  0,  0, 76,  0,  0,  0,  0,  1,  1,  0 }),
	riga("STRINGS 2",  {  5, 77,  1,  0,  0,  1,  0, 39,  0, 89,  0,  0,  0,  0,127,  0, 53,  0,127, 57, 53,  0,127, 57,  0,  0,  0, 52,  0,  0,  0,  0,  2,  1,  0 }),
	riga("STRINGS 3",  {  5, 90,  1,126,  0,  1,  0, 38,  0, 64,  0,  0,  0,  0,127,  0, 38,  0,126, 76, 38,  0,126, 76,  0,  0,  0, 38,103,  0,  0,  0,  2,  1,  1 }),
	riga("ORGAN 1",    {  2, 65,  0,126,  0,  1,  0, 65,  0, 51, 75, 58,  0,  0,127,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  0, 25,103,  0,  0,  0,  1,  1,  0 }),
	riga("ORGAN 2",    {  2, 70,  1,109,  0,  1,  0, 65,  0, 46, 70, 51,  0,  0,127,  0,  0, 14,  0, 13,  0, 14,  0, 13,  0,  1,  0, 65, 46,  0,  0,  0,  1,  1,  0 }),
	riga("ORGAN 3",    {  2, 75,  1,109,  0,  2,  0, 65,  0, 46, 70, 46,  0,  0,127,  0,  0, 13,  0, 13,  0, 13,  0, 13,  0,  1,  0, 70, 51,  0,  0,  0,  2,  1,  0 }),
	riga("BRASS",      {  0,  0,  0,  0,  0,  1,  0, 89,  0,  0,  0,109,  0,  0, 52,  0, 33, 51, 77, 27, 33, 51, 77, 27,  0,  0,  0, 65, 83, 19,  0,  0,  1,  1,  0 }),
	riga("PHASEBRASS", {  5,127,  2,  0,  0,  1,  0, 52,  0, 38, 13, 70,  0,  0,127,  0, 25, 58, 58, 38, 25, 58, 58, 38,  0,  1,  0, 76,  0,  0,  0,  0,  1,  1,  0 }),
	// banco 2
	riga("PIANO 1",    {  2, 76,  0,  0,  0,  1,  0, 89,  0, 13,  0, 89,  0,  0, 51,  0,  0,109, 19, 38,  0,109, 19, 38,  0,  0,  0, 76, 38, 57,  0,  0,  0,  1,  1 }),
	riga("PIANO 2",    {  2, 53,  0, 58,  0,  2,  0,109,  0, 46,  0, 33,  0, 25,102,  0,  0, 97,  0, 46,  0, 97,  0, 46,  0,  0,  0, 52,  0,  0,  0,  0,  0,  1,  0 }),
	riga("CELESTA",    {  5, 65,  2,  0,  0,  1,  0, 75,  1, 44,102,  0,  0,  0,121,  0,  0, 83, 27, 70,  0, 83, 27, 70,  0,  0,  0, 46, 76,  0,  0,  0,  0,  1,  0 }),
	riga("MELLOW PNO", {  2, 65,  0,  0,  0,  1,  0, 89,  0, 38,  0, 33,  0, 13,114,  0, 13, 97, 27,109, 13, 97, 27,109,  0,  0,  0, 65,  0,  0,  0,  0,  1,  1,  1 }),
	riga("HARPSI 1",   {  2, 38,  0, 89,  0,  2,  0, 52,  1, 39,  0, 65,  0,  0, 90,  0,  0, 76, 46, 33,  0, 76, 46, 33,  0,  0,  0, 65, 51,  0,  0,  0,  1,  1,  0 }),
	riga("HARPSI 2",   {  2, 27,  0,109,  0,  2,  0, 62,  1, 62, 33, 39,  0,  0,121,  0,  0, 66, 19, 65,  0, 66, 19, 65,  0,  0,  0, 70, 76,  0,  0,  0,  2,  1,  0 }),
	riga("GUITAR",     {  2, 76,  0,  0,  0,  1,  0,117,  2, 38,  0, 58,  0, 19, 65,  0,  0, 75, 46, 83,  0, 75, 46, 83,  0,  0,  0, 75, 75,  0,  0,  0,  0,  1,  0 }),
	riga("SYNTH HARP", {  0,  0,  0,  0,  0,  1,  0, 76,  0, 38,  0, 65,  0,  0,109,  0,  0, 75, 38, 66,  0, 75, 38, 66,  0,  0,  0, 39,103,  0,  0,  0,  1,  1,  1 }),
	// banco 3
	riga("BASS 1",     {  5, 65,  0, 39,  0,  0,  0, 65,  0, 39, 33, 46,  0,  0,  0,  0,  0, 51, 13, 33,  0, 51, 13, 33,  0,  1,  0, 65, 76,  0,  0,  0,  1,  1,  0 }),
	riga("BASS 2",     {  5, 64,  0,  0,  0,  0,  0, 52,  0, 38, 58, 58,  0,  0, 65,  0,  0, 38, 46, 33,  0, 38, 46, 33,  0,  1,  0, 62, 76,  0,  0,  0,  1,  1,  0 }),
	riga("CLAVICH 1",  {  2,102,  0,  0,  0,  0,  0, 90,  0,  0, 39,102,  0,  0, 77,  0,  0, 64, 46, 19,  0, 64, 46, 19,  0,  0,  0, 76, 33, 51,  0,  0,  1,  1,  1 }),
	riga("CLAVICH 2",  {  2,102,  0,  0,  0,  0,  0,127,  1, 75, 89, 25,  0, 33, 89,  0,  0, 58, 27, 27,  0, 58, 27, 27,  0,  0,  0, 13,  0,  0,  0,  0,  0,  1,  0 }),
	riga("PIZZ 1",     {  2, 46,  0,  0,  0,  1,  0,109,  0, 58, 38, 38,  0, 38,127,  0,  0, 25, 46, 75,  0, 25, 46, 75,  0,  0,  0, 65, 76,  0,  0,  0,  1,  1,  0 }),
	riga("PIZZ 2",     {  2, 27,  0, 39,  0,  2,  0, 76,  0, 65, 38, 38,  0,  0,127,  0,  0, 38, 38, 51,  0, 38, 38, 51,  0,  0,  0, 62, 76,  0,  0,  0,  2,  1,  0 }),
	riga("XYLOPHONE",  {  6, 65,  0,126,  0,  2,  0,127,  1, 58, 65, 39,  0,  0, 77,  0,  0, 46,  0, 46,  0, 46,  0, 46,  0,  0,  0, 65,  0,  0,  0,  0,  0,  1,  0 }),
	riga("GLOCKENSPL", {  2,  0,  0,  0,  0,  2,  0,114,  1, 57, 65, 38,  0,  0, 75,  0,  0, 38, 38, 64,  0, 38, 38, 64,  0,  0,  0, 65,  0,  0,  0,  0,  0,  1,  0 }),
	// banco 4
	riga("VIOLIN",     {  0,  0,  1,  0,  0,  1,  0, 89,  1, 83,  0,  0,  0,  0,127,  0, 52,  0,127, 58, 52,  0,127, 58,  0,  0,  0, 75, 76, 28,  0,  0,  0,  1,  0 }),
	riga("TRUMPET",    {  0,  0,  0,  0,  0,  1,  0, 90,  0,  0,  4,109,  0,  0, 53,  0, 33, 53, 76, 28, 33, 53, 76, 28,  0,  0,  0, 33, 83, 19,  0,  0,  0,  1,  0 }),
	riga("HORN",       {  0,  0,  0,  0,  0,  1,  0, 90,  0, 27,  0, 70,  0, 25, 52,  0, 51, 64, 75, 38, 51, 64, 75, 38,  0,  0,  0, 33, 83,  0,  0,  0,  0,  1,  0 }),
	riga("TUBA",       {  0,  0,  0,  0,  0,  0,  0,127,  0, 19,  0, 75,  0,  0, 52,  0, 38, 51, 51, 38, 38, 51, 51, 38,  0,  0,  0, 33, 89, 19,  0,  0,  0,  1,  0 }),
	riga("FLUTE",      {  0,  0,  0,  0, 19,  2,  0,127,  1, 62,  0,  0,  0, 25, 76,  0, 25, 76, 64, 33, 25, 76, 64, 33,  0,  0,  0, 70, 64,  0,  0,  0,  0,  1,  0 }),
	riga("CLARINET",   {  2,  0,  0,  0,  0,  1,  0, 75,  1, 62, 38, 33,  0,  0, 75,  0, 33, 76, 76, 33, 33, 76, 76, 33,  0,  0,  0, 65, 83, 19,  0,  0,  0,  1,  0 }),
	riga("OBOE",       {  2, 83,  0,  0,  0,  1,  0,127,  3, 58, 65, 33,  0,  0, 70,  0, 25, 76, 75, 33, 25, 76, 75, 33,  0,  0,  0, 70, 83, 19,  0,  0,  0,  1,  0 }),
	riga("ENGL HORN",  {  2, 83,  0,  0,  0,  0,  0,127,  3, 64, 90,  0,  0, 19, 65,  0, 25, 76, 75, 33, 25, 76, 75, 33,  0,  0,  0, 65, 89, 28,  0,  0,  0,  1,  0 }),
	// banco 5
	riga("FUNNY CAT",  {  0,  0,  0,  0,  0,  1,  0,109,  1, 19, 97, 65,  0, 25, 65,  0, 33, 52,126, 13, 33, 52,126, 13,  0,  0,  0, 77, 19, 39,  0,  0,  0,  1,  1 }),
	riga("WAH BRASS",  {  0,  0,  0,  0,  0,  1,  0, 89,  0, 38, 91, 58,  0,  0, 75,  0, 38, 38, 53, 25, 38, 38, 53, 25,  0,  1,  0, 76, 25, 38,  0,  0,  0,  1,  1 }),
	riga("PHASE COMB", {  5,109,  0,  0,  0,  1,  0, 39,  0, 83, 28, 38,  0,  0, 25,  0,  0, 91, 27, 25,  0, 91, 27, 25,  0,  0,  0, 76, 27,  0,  0,  0,  1,  1,  1 }),
	riga("REED 1",     {  2,  0,  0,  0,  0,  1,  0, 76,  0, 13, 76, 89,  0,  0, 65,  0,  0,114, 64, 14,  0,114, 64, 14,  0,  1,  0, 76, 27, 52,  0,  0,  1,  1,  1 }),
	riga("POPCORN",    {  6,  0,  0,127,  0,  2,  0,109,  1, 33, 27, 70,  0,  0,127,  0,  0, 38, 25,  0,  0, 38, 25,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  0 }),
	riga("REED 2",     {  6,  0,  0,127,  0,  2,  0, 65,  0, 28,  0, 75,  0,  0,109,  0,  0, 75, 38, 77,  0, 75, 38, 77,  0,  0,  0, 38,103,  0,  0,  0,  1,  1,  1 }),
	riga("REED 3",     {  6, 70,  0,126,  0,  2,  0, 76,  0, 38, 28, 38,  0,  0,127,  0, 38,  0,126, 25, 38,  0,126, 25,  0,  0,  0, 76, 27, 25,  0,  0,  0,  1,  1 }),
	riga("PWM CHORUS", {  2, 65,  1,126,  0,  1,  0, 25,  0,103,  0,  0,  0,  0,121,  0, 38,  0,126, 58, 38,  0,126, 58,  0,  0,  0, 39,  0,  0,  0,  0,  2,  1,  1 }),
	// banco 6
	riga("SYNTH ORG",  {  2, 83,  0, 97,  0,  1,  0, 65,  0, 33,  0, 65,  0, 27, 89,  0,  0, 25, 66, 33,  0, 25, 66, 33,  0,  1,  0, 58, 76,  0,  0,  0,  2,  1,  0 }),
	riga("EFFECT 1",   {  5,126,  0, 89,  0,  2,  0, 89,  0, 77,  0, 58,  1,  0, 90,  0,  0, 66,  0, 75,  0, 66,  0, 75,  0,  0,  0, 58, 77, 19,  0,  0,  1,  1,  0 }),
	riga("EFFECT 2",   {  0, 38,  1, 83,  0,  1,  0, 52,  0, 83, 38, 52,  1,  0, 14,  0, 83, 70, 25, 83, 83, 70, 25, 83,  0,  1,  0, 70,116,  0,  0,  0,  1,  1,  0 }),
	riga("SPACE HARP", {  0,  0,  2,  0,  0,  1,  0, 76,  0, 83, 65, 70,  0,  0,121,  0,  0,109,109,116,  0,109,109,116,  0,  0,  0, 70,  0, 28,  0,  0,  1,  1,  0 }),
	riga("FUNK",       {  5, 76,  0,127,  0,  1,  0, 25,  0, 97, 76, 65,  1,  0, 58,  0, 75, 65,  0,  0, 75, 65,  0,  0,  0,  1,  0, 38, 33,  0,  0,  0,  1,  1,  0 }),
	riga("SPACE 1",    {  2, 58,  0,127,  0,  1,  0, 39,  0, 83, 89, 70,  1,  0,127,  0,  0,102,  0, 39,  0,102,  0, 39,  0,  1,  0, 77, 89, 27,  0,  0,  1,  1,  0 }),
	riga("MYSTERIOUS", {  5,109,  2,  0,  0,  1,  0, 62,  0,103, 89, 76,  1, 37,  0,  0,  0,126,  0,127,  0,126,  0,127,  0,  0,  0, 76,109, 25,  0,  0,  0,  1,  0 }),
	riga("SPACE 2",    {  5, 76,  0,  0,  0,  1,  0, 28,  0, 27,109, 76,  0,  0,121,  0,127,127,127,127,127,127,127,127,  0,  0,  0, 39, 38,  0,  0,  0,  1,  1,  0 }),
	// banco 7
	riga("PERCUSS 1",  {  6,  0,  2,  0,127,  2,  0,127,  1, 51,127, 19,  0,  0,127,  0,  0, 38,  0, 58,  0, 38,  0, 58,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  0 }),
	riga("PERCUSS 2",  {  6,  0,  2,  0,  0,  1,  0,127,  1, 65,127, 46,  1,  0,127,  0,  0, 38,  0, 52,  0, 38,  0, 52,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  0 }),
	riga("WHISTLE",    {  6,  0,  0,  0, 27,  2,  0,109,  1, 46,121, 19,  0, 28,127,  0, 38,  0,127, 13, 38,  0,127, 13,  0,  0,  0, 70, 64,  0,  0,  0,  0,  1,  0 }),
	riga("EFFECT 3",   {  6,  0,  2,  0,  0,  1,  0,121,  1, 46,127,  0,  0, 25,127,  0,  0, 58, 75, 89,  0, 58, 75, 89,  0,  0,  0, 70, 53,  0,  0,  0,  0,  1,  0 }),
	riga("UFO",        {  6,  0,  0,  0, 25,  2,  0, 53,  0,  0,127, 89,  0, 51,127,  0,  0, 76,126,109,  0, 76,126,109,  0,  0,  0, 76,  0,  0,  0,  0,  1,  1,  0 }),
	riga("SPACE 3",    {  6,  0,  0,  0, 25,  2,  0, 65,  0, 65,126, 52,  1,  0,127,  0,  0,126,  0,109,  0,126,  0,109,  0,  0,  0, 75,  0,  0,  0,  0,  1,  1,  0 }),
	riga("SURF",       {  6,  0,  2,  0,127,  1,  0,117,  0, 76,  0,  0,  0, 76,127,  0,  0, 51,127,109,  0, 51,127,109,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  0 }),
	riga("SYNTH DRUM", {  6,  0,  2,  0,  0,  1,  0, 76,  0, 27,127, 52,  0,  0,127,  0,  0, 66,  0, 76,  0, 66,  0, 76,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  1 }),
	// banco 8
	riga("POLYSYNTH",  {  0,  0,  0,  0,  0,  1,  0,103,  1, 43, 25, 23,  0,  0, 50, 30,  8, 37, 60, 22,  8, 37,110, 22, 20,  0,  0, 55,  8,  7,  1, 30,  1,  0,  0 }),
	riga("STAB",       {  5, 60,  0,  0,  0,  1,  0, 69,  1, 48, 40, 41,  0,  0, 50, 40,  0, 17, 20,  7,  0, 27,  0,  7, 30,  0,  0, 55,  0,  0,  1, 25,  1,  0,  0 }),
	riga("ARPEGGIO",   {  2, 60,  0,  0,  0,  1,  0, 89,  0, 30, 60, 31,  0,  0, 60, 40,  0, 13, 10,  2,  0, 24, 20,  2, 30,  0,  0, 55,  0,  0,  0,  0,  1,  0,  0 }),
	riga("BELLS",      {  4,  0,  0,  0,  0,  2,  0, 71,  0,116,  0,  0,  0,  0,  0,  0,  0, 24,100, 61,  0, 61,  0, 61, 40,  0,  0, 55,  0,  0,  1, 40,  2,  0,  0 }),
	riga("CRYSTAL",    {  3,  0,  0,  0,  0,  2,  0, 86,  0, 73, 70,  0,  0,  2, 60,  0,  0, 24,100, 51, 14, 51, 60, 51, 30,  0,  0, 43,  0,  0,  1, 15,  3,  0,  0 }),
	riga("DARK",       {  5, 60,  0, 79,  0,  0,  0, 79,  0, 14, 60,  0,  0,  6, 40,  0,  0, 24,100, 47, 69, 56,120, 56,  0,  0,  0, 15,  0,  0,  1, 30,  2,  0,  0 }),
	riga("FAR ECHO",   {  2, 80,  1,  0,  0,  1,  0, 83,  1, 48, 30, 10,  0,  0, 50, 30,  0, 33, 30, 51, 14, 47, 70, 67, 20,  0,  0, 37,  0,  0,  1, 20,  2,  0,  0 }),
	riga("INIT",       {  0,  0,  0,  0,  0,  1,  0, 84,  0,116,  0,  0,  0,  0,  0,  0,  0, 24,100,  7,  0, 24,100,  7,  0,  0,  0, 55,  0,  0,  0,  0,  0,  1,  0 }),
};

struct SuonoFabbrica { const char* nome; Suono s; };

inline SuonoFabbrica suono_fabbrica(int n)
{
	const RigaSuono& r = SUONI_FABBRICA[n < 0 || n >= NUM_SUONI ? 0 : n];
	Suono s;
	for (int i = 0; i < NUM_PARAMETRI; i++) s.*PARAMETRI[i].campo = r.v[i];
	return { r.nome, s };
}

// numero del suono come sul pannello: banco e suono nel banco, "11" ... "88"
inline void numero_suono_testo(int n, char* t)
{
	int k = n < 0 || n >= NUM_SUONI ? 0 : n;
	t[0] = (char)('1' + k / SUONI_PER_BANCO);
	t[1] = (char)('1' + k % SUONI_PER_BANCO);
	t[2] = 0;
}
