/* Pruebas del cálculo de zonas. Compilar:
 *   cc -std=c11 -Wall -Wextra -Isrc tests/test-zonas.c src/zonas-calculo.c -o test-zonas && ./test-zonas
 */
#include <math.h>
#include <stdio.h>

#include "zonas-tiktok.h"

static int fallos = 0;

static void igual(float esperado, float real, const char *nombre)
{
	if (fabsf(esperado - real) < 0.01f) {
		printf("  OK    %s\n", nombre);
	} else {
		printf("  FALLA %s (esperado %.2f, obtenido %.2f)\n", nombre, esperado, real);
		fallos++;
	}
}

static int se_tocan(struct zona_rect a, struct zona_rect b)
{
	return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static struct zonas_config por_defecto(void)
{
	struct zonas_config c = {true, true, true, 0.12f, 0.30f, 0.80f, 0.16f, 0.45f};
	return c;
}

int main(void)
{
	struct zona_rect z[3], libre;
	const float W = 1080.0f, H = 1920.0f;

	printf("Medidas por defecto en 1080x1920\n");
	struct zonas_config c = por_defecto();
	size_t n = zonas_tiktok_calcular(&c, W, H, z, 3, &libre);
	igual(3, (float)n, "tres zonas tapadas");
	igual(0, z[0].y, "arriba empieza en y=0");
	igual(1920 * 0.12f, z[0].h, "arriba mide 12% del alto");
	igual(1920 - 1920 * 0.30f, z[1].y, "comentarios empiezan al 70%");
	igual(1080 * 0.80f, z[1].w, "comentarios miden 80% del ancho");
	igual(1080 - 1080 * 0.16f, z[2].x, "botones pegados a la derecha");
	igual(1920 * 0.45f, z[2].y, "botones empiezan al 45%");
	igual(1920, z[2].y + z[2].h, "botones llegan hasta abajo");

	int toca = 0;
	for (size_t i = 0; i < n; i++)
		toca |= se_tocan(libre, z[i]);
	igual(0, (float)toca, "la zona libre no toca ninguna zona tapada");
	igual(1, libre.w > 0 && libre.h > 0, "la zona libre no está vacía");

	printf("Zonas desactivadas\n");
	c = por_defecto();
	c.zona_arriba = c.zona_comentarios = c.zona_botones = false;
	n = zonas_tiktok_calcular(&c, W, H, z, 3, &libre);
	igual(0, (float)n, "sin zonas no dibuja nada");
	igual(W, libre.w, "la zona libre ocupa todo el ancho");
	igual(H, libre.h, "la zona libre ocupa todo el alto");

	printf("Valores fuera de rango\n");
	c = por_defecto();
	c.arriba_alto = 2.0f;
	c.botones_desde = -1.0f;
	n = zonas_tiktok_calcular(&c, W, H, z, 3, &libre);
	igual(H, z[0].h, "un alto mayor a 100% se limita al lienzo");
	igual(0, libre.h, "si arriba tapa todo, no queda zona libre");

	printf("Botones que empiezan dentro de la franja de arriba\n");
	c = por_defecto();
	c.botones_desde = 0.05f;
	n = zonas_tiktok_calcular(&c, W, H, z, 3, &libre);
	igual(1920 * 0.12f, z[2].y, "los botones se corren bajo la franja de arriba");

	printf("max_out respetado\n");
	c = por_defecto();
	n = zonas_tiktok_calcular(&c, W, H, z, 1, NULL);
	igual(1, (float)n, "no escribe más rectángulos de los pedidos");

	printf("\n%s\n", fallos ? "Hay pruebas que fallaron" : "Todas las pruebas pasaron");
	return fallos ? 1 : 0;
}
