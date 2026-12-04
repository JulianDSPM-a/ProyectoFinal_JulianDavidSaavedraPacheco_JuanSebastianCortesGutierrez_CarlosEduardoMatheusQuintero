#ifndef OLED_H
#define OLED_H
enum { OLED_PASOS_INICIO = 11 };
int oled_iniciar_paso(unsigned paso);
int oled_linea(unsigned pagina, const char *texto);
#endif
