@echo off
rem Compila RNNoise 0.2 (red neuronal de supresion de ruido, licencia BSD). %1 = carpeta de salida
cd /d "%~dp0"
set F=-O2 -w -I. -DRNN_ENABLE_X86_RTCD -DCPU_INFO_BY_C -ffunction-sections -fdata-sections -Wa,-muse-unaligned-vector-move
for %%f in (denoise rnn pitch kiss_fft celt_lpc nnet nnet_default parse_lpcnet_weights rnnoise_data rnnoise_tables x86\x86cpu x86\x86_dnn_map) do gcc %F% -c %%f.c -o "%~1\rn_%%~nf.o" || exit /b 1
gcc %F% -msse4.1 -c x86\nnet_sse4_1.c -o "%~1\rn_sse.o" || exit /b 1
gcc %F% -mavx -mfma -mavx2 -c x86\nnet_avx2.c -o "%~1\rn_avx2.o" || exit /b 1
