#ifndef DM32_YSF_WIRESX_H
#define DM32_YSF_WIRESX_H

#include <stdbool.h>
#include <stdint.h>
#include "ysf_core.h"

#define WX_ROOM_ID_LEN    5   // 5 dígitos del ID de sala
#define WX_ROOM_NAME_LEN  16  // nombre de la sala (16 chars)

typedef enum {
    WX_IDLE,             // nada haciendo
    WX_CONNECTING,       // esperando CONNECT reply
    WX_LINKED,           // conectado a una sala/nodo
    WX_DISCONNECTING,    // esperando UNLINK reply
    WX_TIMEOUT,          // timeout 6000 ms
    WX_REFUSED,          // rechazado por el gateway
} wx_state_t;

typedef struct {
    wx_state_t state;
    uint32_t started_ms;
    uint8_t  room_id[WX_ROOM_ID_LEN];
    char     room_name[WX_ROOM_NAME_LEN + 1];
} wx_view_t;

typedef struct {
    wx_state_t state;
    uint8_t  room_id[WX_ROOM_ID_LEN];
    char     room_name[WX_ROOM_NAME_LEN + 1];
} wx_snapshot_t;

extern volatile wx_view_t wx;

void ysf_wiresx_snapshot(wx_snapshot_t *out);

void ysf_wiresx_init(void);
bool ysf_wiresx_active(void);
wx_state_t ysf_wiresx_state(void);

/* Conecta a una sala de 5 digitos. */
bool ysf_wiresx_connect(const uint8_t room_id[5]);

/* Desconecta (UNLINK). */
bool ysf_wiresx_disconnect(void);

/* Procesa una trama Data FR recibida del aire: true si fue un comando Wires-X consumido. */
bool ysf_wiresx_rx_data(const uint8_t *dch1, int len1, const uint8_t *dch2, int len2, const ysf_fich_t *fich);

/* Procesa una respuesta WIRES-X recibida en un frame YSF normal (VD2) cuyo DCH-1(fn=0)
   empieza con 0x5D. dch1: 20 bytes de datos del DCH-1. */
bool ysf_wiresx_rx_vd2(const uint8_t *dch1, int len1);

/* Tick periodico (llamar cada ~100 ms): gestiona timeouts. */
void ysf_wiresx_tick(uint32_t now_ms);

#endif
