/* Compact MD5 (RFC 1321), used only to verify game.dll and logic.dll before touching the engine. */
#ifndef WTO_MD5_H
#define WTO_MD5_H

typedef struct {
    unsigned int  state[4];
    unsigned int  count[2];   /* bit count, low then high */
    unsigned char buffer[64];
} md5_ctx;

void md5_init(md5_ctx *c);
void md5_update(md5_ctx *c, const unsigned char *data, unsigned len);
void md5_final(md5_ctx *c, unsigned char digest[16]);

#endif
