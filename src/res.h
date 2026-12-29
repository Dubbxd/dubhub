// SPDX-License-Identifier: GPL-3.0-only
#pragma once
enum { FONT_1 = 10, IMG_YETI = 20, IMG_ROG = 30, IMG_CAM, IMG_MON, IMG_MOUSE, IMG_KEY, IMG_GPU, IMG_HEAD, IMG_MIC };
// formas de los demás equipos: el recurso 50 + su posición. catalogo.txt dice cuál usa cada modelo
enum { IMG_FORMA = 50 };
inline constexpr const wchar_t* FORMAS[] = {L"r_blanco", L"r_diestro", L"r_cable", L"r_panal", L"r_oficina", L"r_botones", L"r_ergo", L"r_vertical", L"m_arana", L"m_placa", L"m_orbe", L"m_radio", L"m_estudio", L"m_mano", L"m_retro", L"m_brazo", L"m_caja", L"c_barra", L"c_redonda", L"c_capsula", L"c_cuadro", L"c_ptz", L"p_v", L"p_alas", L"p_ancha", L"a_lado", L"a_frente", L"a_boton", L"o_altavoz", L"t_tkl", L"t_75", L"t_60", L"t_oficina", L"t_blanco", L"t_reposo", L"b_placa", L"l_laptop"};
