#ifndef DM32_YSF_WIRESX_H
#define DM32_YSF_WIRESX_H

#include <stdbool.h>
#include <stdint.h>
#include "ysf_core.h"

#define WX_ROOM_ID_LEN    5   // 5 dígitos del ID de sala
#define WX_ROOM_NAME_LEN  16  // nombre de la sala (16 chars)
#define WX_LIST_PER_PAGE  20  // entradas por página (respuesta ALL)

typedef enum {
    WX_IDLE,             // nada haciendo
    WX_LIST,             // mostrando lista de hosts (ALL)
    WX_CONNECTING,       // esperando CONNECT reply
    WX_LINKED,           // conectado a una sala/nodo
    WX_DISCONNECTING,    // esperando UNLINK reply
    WX_TIMEOUT,          // timeout 6000 ms
    WX_REFUSED,          // rechazado por el gateway
} wx_state_t;

typedef struct {
    uint8_t id[WX_ROOM_ID_LEN];   // "00014" (sin NUL, usar WX_ROOM_ID_LEN)
    char    name[WX_ROOM_NAME_LEN + 1];
    uint8_t activity[3];          // "000" ..
} wx_host_t;

typedef struct {
    wx_state_t state;
    uint32_t started_ms;          // marca para timeout
    uint8_t  room_id[WX_ROOM_ID_LEN];
    char     room_name[WX_ROOM_NAME_LEN + 1];
    // lista ALL
    uint8_t  list_page;           // 0, 1, 2 ..
    uint8_t  list_total;          // total de hosts (max 999)
    uint8_t  list_count;          // cuantos hay en esta pagina
    wx_host_t list[WX_LIST_PER_PAGE];
    // reensamblado de respuesta ALL (multi-frame de 20 bytes)
    uint8_t  rx_buf[1100];        // buffer para respuesta ALL completa
    uint16_t rx_len;              // bytes recibidos del ALL
    bool     rx_all;              // estamos recibiendo una respuesta ALL
} wx_view_t;

extern volatile wx_view_t wx;

void ysf_wiresx_init(void);
bool ysf_wiresx_active(void);
wx_state_t ysf_wiresx_state(void);

/* Solicita la lista de hosts (comando ALL, pagina 0). */
bool ysf_wiresx_list_request(void);

/* Solicita la siguiente pagina de hosts (indice +20). */
bool ysf_wiresx_list_next(void);

/* Conecta a una sala de 5 digitos. */
bool ysf_wiresx_connect(const uint8_t room_id[5]);

/* Desconecta (UNLINK). */
bool ysf_wiresx_disconnect(void);

/* Procesa una trama Data FR recibida del aire: true si fue un comando Wires-X consumido. */
/* dch1: primeros 20 bytes del canal de datos 1; dch2: siguientes 20 bytes (puede ser NULL) */
/* fich: FICH del frame (para saber fn/ft del reensamblado multi-frame) */
bool ysf_wiresx_rx_data(const uint8_t *dch1, int len1, const uint8_t *dch2, int len2, const ysf_fich_t *fich);

/* Tick periodico (llamar cada ~100 ms): gestiona timeouts. */
void ysf_wiresx_tick(uint32_t now_ms);

#endif
