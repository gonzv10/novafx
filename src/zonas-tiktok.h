/*
NovaFX Zonas TikTok
Copyright (C) 2026 NovaFX Pack contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Rectángulo en píxeles del lienzo. */
struct zona_rect {
	float x, y, w, h;
};

/* Configuración de las zonas, con medidas en fracción del lienzo (0..1). */
struct zonas_config {
	bool zona_arriba;
	bool zona_comentarios;
	bool zona_botones;
	float arriba_alto;
	float comentarios_alto;
	float comentarios_ancho;
	float botones_ancho;
	float botones_desde;
};

/*
 * Calcula los rectángulos tapados por TikTok (hasta max_out) y, si libre != NULL,
 * el rectángulo libre más grande. Devuelve cuántos rectángulos tapados escribió.
 */
size_t zonas_tiktok_calcular(const struct zonas_config *cfg, float ancho, float alto, struct zona_rect *out,
			     size_t max_out, struct zona_rect *libre);

#ifdef __cplusplus
}
#endif
