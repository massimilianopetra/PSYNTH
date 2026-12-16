# Firmware della scheda video PPS3 (Pico 2, RP2350). Compilare con compila.sh.
# Le regole dei chip (TMS9918A, AY-3-8910, SCC, YM3812) sono gli stessi file dell'emulatore.
cmake_minimum_required(VERSION 3.13)
set(PICO_BOARD pico2)
include(pico_sdk_import.cmake)
project(scheda C CXX ASM)
pico_sdk_init()

set(EMU ${CMAKE_CURRENT_LIST_DIR}/../../../../Emulator/src/video)
set(SYS_KHZ 252000 CACHE STRING "clock di sistema in kHz (252000 o 150000)")

add_executable(scheda
    src/main.cpp src/vga.cpp src/audio.cpp
    src/vga_linea.cpp src/pwm_audio.cpp src/schermi_prova.cpp src/collegamento.cpp src/sigla.cpp
    ${EMU}/p9938.cpp ${EMU}/p9938_comandi.cpp ${EMU}/ay8910.cpp ${EMU}/scc.cpp ${EMU}/opl2.cpp
    ${EMU}/scheda_video.cpp ${EMU}/tradu2413.cpp ${EMU}/opll.cpp)
target_include_directories(scheda PRIVATE src ${EMU})
# TMS_DUE_CORE: registro di stato del VDP protetto tra i due core (vga.cpp); SENZA_MICROSD: niente
# controller di file del PC in scheda_video.cpp. Modo FM 0 = opll.cpp (YM2413), modo 1 = opl2.cpp
# (YM3812); tradu2413.cpp (YM2413 tradotto sul YM3812, alternativa scartata) serve solo al linker
target_compile_definitions(scheda PRIVATE SYS_KHZ=${SYS_KHZ} TMS_DUE_CORE SENZA_MICROSD)
# USB (14/12/2026, misurato sul Pico): con i valori dell'SDK (buffer da 64 byte, servizio USB ogni 1 ms)
# la seriale riceve un pacchetto al millisecondo, ~64 KB/s: troppo poco per lo stato da 131 KB e il flusso di
# pps3.exe. Trasferimenti da 512 byte, coda di ricezione da 4 KB, servizio ogni 200 us.
target_compile_definitions(scheda PRIVATE CFG_TUD_CDC_EP_BUFSIZE=512 CFG_TUD_CDC_RX_BUFSIZE=4096
    PICO_STDIO_USB_TASK_INTERVAL_US=200)
target_compile_options(scheda PRIVATE -O2 -Wall)
pico_generate_pio_header(scheda ${CMAKE_CURRENT_LIST_DIR}/src/vga.pio)
target_link_libraries(scheda pico_stdlib pico_multicore hardware_pio hardware_dma hardware_pwm hardware_irq)
# tutto il programma in RAM: tempi regolari per VGA e audio (niente attese della flash)
pico_set_binary_type(scheda copy_to_ram)
pico_enable_stdio_usb(scheda 1)
pico_enable_stdio_uart(scheda 0)
pico_add_extra_outputs(scheda)
