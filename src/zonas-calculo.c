/*
NovaFX Zonas TikTok
Copyright (C) 2026 NovaFX Pack contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/

/* Cálculo de las zonas. No depende de OBS, así se puede probar solo (tests/test-zonas.c). */

#include "zonas-tiktok.h"

static float clamp01(float v)
{
	return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

size_t zonas_tiktok_calcular(const struct zonas_config *cfg, float ancho, float alto, struct zona_rect *out,
			     size_t max_out, struct zona_rect *libre)
{
	size_t n = 0;
	float arriba = cfg->zona_arriba ? clamp01(cfg->arriba_alto) * alto : 0.0f;
	float com_alto = cfg->zona_comentarios ? clamp01(cfg->comentarios_alto) * alto : 0.0f;
	float com_ancho = clamp01(cfg->comentarios_ancho) * ancho;
	float bot_ancho = cfg->zona_botones ? clamp01(cfg->botones_ancho) * ancho : 0.0f;
	float bot_desde = clamp01(cfg->botones_desde) * alto;

	/* Los botones nunca empiezan dentro de la franja de arriba. */
	if (bot_desde < arriba)
		bot_desde = arriba;

	if (arriba > 0.0f && n < max_out)
		out[n++] = (struct zona_rect){0.0f, 0.0f, ancho, arriba};

	if (com_alto > 0.0f && com_ancho > 0.0f && n < max_out)
		out[n++] = (struct zona_rect){0.0f, alto - com_alto, com_ancho, com_alto};

	if (bot_ancho > 0.0f && bot_desde < alto && n < max_out)
		out[n++] = (struct zona_rect){ancho - bot_ancho, bot_desde, bot_ancho, alto - bot_desde};

	if (libre) {
		/* Zona libre: el rectángulo más grande que no toca ninguna zona tapada. */
		float x0 = 0.0f;
		float y0 = arriba;
		float x1 = ancho - bot_ancho;
		float y1 = alto - com_alto;
		if (bot_ancho > 0.0f && bot_desde < y1 && bot_desde > y0) {
			/* Los botones bajan hasta abajo: el rectángulo libre puede ser ancho hasta
			 * donde empiezan, o angosto hasta donde empiezan los comentarios.
			 * Elegimos el de mayor área. */
			float area_ancho = (ancho - x0) * (bot_desde - y0);
			float area_angosto = (x1 - x0) * (y1 - y0);
			if (area_ancho > area_angosto) {
				x1 = ancho;
				y1 = bot_desde;
			}
		}
		if (x1 < x0)
			x1 = x0;
		if (y1 < y0)
			y1 = y0;
		*libre = (struct zona_rect){x0, y0, x1 - x0, y1 - y0};
	}
	return n;
}
