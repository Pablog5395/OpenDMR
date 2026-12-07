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
    uint8_t id[WX_ROOM_ID_LEN + 1];   // "00014" + NUL
    char    name[WX_ROOM_NAME_LEN + 1];
    uint8_t activity[4];              // "000" + NUL
} wx_host_t;

typedef struct {
    wx_state_t state;
    uint32_t started_ms;          // marca para timeout
    uint8_t  room_id[WX_ROOM_ID_LEN];
    char     room_name[WX_ROOM_NAME_LEN + 1];
    // lista ALL
    uint8_t  list_page;           // 0, 1, 2 ..
    uint16_t list_total;          // total de hosts (hasta 999)
    uint8_t  list_count;          // cuantos hay en esta pagina
    wx_host_t list[WX_LIST_PER_PAGE];
    // reensamblado de respuesta ALL (multi-frame de 20 bytes)
    uint8_t  rx_buf[1100];        // buffer para respuesta ALL completa
    uint16_t rx_len;              // bytes recibidos del ALL
    bool     rx_all;              // estamos recibiendo una respuesta ALL
    // diagnostico: ultima respuesta ALL recibida directamente (frame VD2)
    uint8_t  rx_direct[20];       // ultimos 20 bytes de respuesta directa
    bool     rx_direct_ok;        // se recibio una respuesta ALL directa
    uint16_t rx_frames;           // tramas Data FR de respuesta aceptadas (HC/CC/TC)
    uint8_t  rx_bt;               // ultimo bloque (BT) de la respuesta en curso
    uint8_t  rx_cur_bn;           // bloque (BN) en el que vamos
    // diagnostico del ultimo intento de parseo
    uint16_t dbg_len;             // rx_len en el momento de parsear
    uint8_t  dbg_hdr[4];          // rx_buf[1..4] (marcador 5D 46 5F 26)
    uint8_t  dbg_28;              // rx_buf[28] (0x0D si el formato es el esperado)
} wx_view_t;

extern volatile wx_view_t wx;

/* Copia para dibujar: el gateway escribe wx desde la tarea de radio mientras la
   pantalla se dibuja en varias pasadas (una por ventana), asi que la pantalla
   toma esta copia una vez por cuadro y dibuja siempre lo mismo (ui.c). */
typedef struct {
    wx_state_t state;
    uint8_t  room_id[WX_ROOM_ID_LEN];
    char     room_name[WX_ROOM_NAME_LEN + 1];
    uint8_t  list_page;
    uint16_t list_total;
    uint8_t  list_count;
    wx_host_t list[WX_LIST_PER_PAGE];
    // diagnostico de la ultima respuesta
    uint16_t rx_frames;
    bool     rx_direct_ok;
    uint16_t dbg_len;
    uint8_t  dbg_hdr[4];
    uint8_t  dbg_28;
} wx_snapshot_t;

void ysf_wiresx_snapshot(wx_snapshot_t *out);

void ysf_wiresx_init(void);
bool ysf_wiresx_active(void);
wx_state_t ysf_wiresx_state(void);

/* Solicita la lista de hosts (comando ALL, pagina 0). */
bool ysf_wiresx_list_request(void);

/* Solicita una pagina concreta (0, 1, 2 ..) de hosts: la busqueda la recorre
   de a 20 salas. */
bool ysf_wiresx_request_page(uint8_t page);

/* Busca salas por subcadena del nombre EN EL GATEWAY (comando SEARCH): el
   gateway filtra y devuelve solo coincidencias, 20 por pagina. page: 0, 1 .. */
bool ysf_wiresx_search(const char *text, uint8_t page);

/* Solicita la siguiente pagina de hosts (indice +20). */
bool ysf_wiresx_list_next(void);

/* Solicita la pagina anterior de hosts. */
bool ysf_wiresx_list_prev(void);

/* Conecta a una sala de 5 digitos. */
bool ysf_wiresx_connect(const uint8_t room_id[5]);

/* Desconecta (UNLINK). */
bool ysf_wiresx_disconnect(void);

/* Procesa una trama Data FR recibida del aire: true si fue un comando Wires-X consumido. */
/* dch1: canal de datos 1 (20 bytes); dch2: canal de datos 2 (20 bytes, puede ser NULL) */
/* fich: FICH del frame (fi/fn/ft/bn/bt para el reensamblado multi-frame) */
bool ysf_wiresx_rx_data(const uint8_t *dch1, int len1, const uint8_t *dch2, int len2, const ysf_fich_t *fich);

/* Procesa una respuesta WIRES-X recibida en un frame YSF normal (VD2) cuyo DCH-1(fn=0)
   empieza con 0x5D. dch1: 20 bytes de datos del DCH-1. */
bool ysf_wiresx_rx_vd2(const uint8_t *dch1, int len1);

/* Tick periodico (llamar cada ~100 ms): gestiona timeouts. */
void ysf_wiresx_tick(uint32_t now_ms);

#endif
