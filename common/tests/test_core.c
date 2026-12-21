/* test_core.c - unit tests with published vectors; runs on every platform.
 * Sources of the vectors: RevEng CRC catalogue (check 0x4B37); Modbus over
 * Serial Line V1.02 (LRC example 11 03 00 6B 00 03 -> 7E); Modbus
 * Application Protocol V1.1b3 (request layouts). */
#include "../include/bussola.h"
#include "../core/registry/json.h"
#include "../../app/update/update.h"
#include "../../app/update/sha256.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0, checks = 0;

#define CHECK(cond, what) do { checks++; if (!(cond)) { failures++; printf("FAIL %s (line %d)\n", what, __LINE__); } } while (0)

static void test_crc(void)
{
    const uint8_t s1[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    const uint8_t s2[] = { 0x02, 0x07 };
    const uint8_t s3[] = { 0x02, 0x03, 0x00, 0x00, 0x00, 0x01 };
    uint8_t f[8];
    uint8_t rnd[256];
    unsigned i;
    CHECK(bs_crc16_modbus(s1, 9u) == 0x4B37u, "CRC check value 4B37");
    CHECK(bs_crc16_modbus(s2, 2u) == 0x1241u, "CRC of 02 07 is 0x1241 (sent 41 12)");
    CHECK(bs_crc16_modbus(s3, 6u) == 0x3984u, "CRC of 02 03 00 00 00 01 is 0x3984 (sent 84 39)");
    memcpy(f, s3, 6u);
    f[6] = 0x84u; f[7] = 0x39u;
    CHECK(bs_crc16_modbus(f, 8u) == 0u, "CRC residue over frame and CRC is 0");
    for (i = 0u; i < sizeof(rnd); i++) rnd[i] = (uint8_t)(i * 37u + 11u);
    for (i = 0u; i <= sizeof(rnd); i += 17u) {
        CHECK(bs_crc16_modbus(rnd, i) == bs_crc16_modbus_table(rnd, i), "table CRC equals bitwise CRC");
    }
}

static void test_lrc(void)
{
    const uint8_t m[] = { 0x11, 0x03, 0x00, 0x6B, 0x00, 0x03 };
    CHECK(bs_lrc(m, 6u) == 0x7Eu, "LRC of 11 03 00 6B 00 03 is 7E");
}

static void test_values(void)
{
    uint16_t r1[2] = { 0x3F80u, 0x0000u }, r2[2] = { 0x0000u, 0x3F80u }, r3[1] = { 0xFFFEu };
    uint16_t r4[2] = { 0x0001u, 0x0002u };
    double v;
    uint8_t b[8];
    char s[64];
    CHECK(bs_decode_value(r1, BS_T_F32, BS_WO_ABCD, 1.0, &v) == BS_OK && v == 1.0, "f32 ABCD 1.0");
    CHECK(bs_decode_value(r2, BS_T_F32, BS_WO_CDAB, 1.0, &v) == BS_OK && v == 1.0, "f32 CDAB 1.0");
    CHECK(bs_decode_value(r3, BS_T_S16, BS_WO_ABCD, 1.0, &v) == BS_OK && v == -2.0, "s16 -2");
    CHECK(bs_decode_value(r4, BS_T_U32, BS_WO_ABCD, 1.0, &v) == BS_OK && v == 65538.0, "u32 ABCD");
    CHECK(bs_decode_value(r4, BS_T_U32, BS_WO_CDAB, 1.0, &v) == BS_OK && v == 131073.0, "u32 CDAB");
    r3[0] = 8400u;
    CHECK(bs_decode_value(r3, BS_T_U16, BS_WO_ABCD, 0.1, &v) == BS_OK && fabs(v - 840.0) < 1e-9, "scale 0.1");
    CHECK(bs_hex_parse("01 03 0a FF", b, sizeof(b)) == 4 && b[2] == 0x0Au && b[3] == 0xFFu, "hex parse");
    CHECK(bs_hex_parse("0", b, sizeof(b)) < 0, "hex odd digits rejected");
    CHECK(bs_hex_parse("zz", b, sizeof(b)) < 0, "hex bad digit rejected");
    bs_hex_format(b, 4u, s, sizeof(s));
    CHECK(strcmp(s, "01 03 0A FF") == 0, "hex format");
}

static void test_framing(void)
{
    bs_session_t s;
    bs_mb_t m;
    uint8_t adu[600], pdu[260];
    const uint8_t req[] = { 0x03, 0x00, 0x6B, 0x00, 0x03 };
    const uint8_t rtu_reply[] = { 0x11, 0x03, 0x02, 0x00, 0x2A, 0, 0 };
    uint8_t r[7];
    uint16_t crc;
    size_t n;
    memset(&s, 0, sizeof(s));
    CHECK(bs_mb_init(&m, &s, "modbus-ascii") == BS_OK, "init ascii");
    n = m.framing->encode(&m, 0x11u, req, sizeof(req), adu, sizeof(adu));
    adu[n] = 0;
    CHECK(n == 17u && strcmp((char *)adu, ":1103006B00037E\r\n") == 0, "ASCII frame of the spec example");
    m.last_fc = 0x03u;
    CHECK(m.framing->decode(&m, 0x11u, adu, n, pdu, sizeof(pdu)) == 5, "ASCII decode own frame");

    CHECK(bs_mb_init(&m, &s, "modbus-rtu") == BS_OK, "init rtu");
    n = m.framing->encode(&m, 0x02u, req, sizeof(req), adu, sizeof(adu));
    CHECK(n == 8u && adu[0] == 0x02u && bs_crc16_modbus(adu, n) == 0u, "RTU frame with valid CRC");
    memcpy(r, rtu_reply, 5u);
    crc = bs_crc16_modbus(r, 5u);
    r[5] = (uint8_t)crc; r[6] = (uint8_t)(crc >> 8);
    m.last_fc = 0x03u;
    CHECK(m.framing->complete(&m, r, 6u) == 0, "RTU incomplete at 6 of 7");
    CHECK(m.framing->complete(&m, r, 7u) == 1, "RTU complete at 7 bytes");
    CHECK(m.framing->decode(&m, 0x11u, r, 7u, pdu, sizeof(pdu)) == 4, "RTU decode");
    r[4] ^= 1u;
    CHECK(m.framing->decode(&m, 0x11u, r, 7u, pdu, sizeof(pdu)) == BS_E_CRC, "RTU corrupted byte gives CRC error");

    CHECK(bs_mb_init(&m, &s, "modbus-tcp") == BS_OK, "init tcp");
    n = m.framing->encode(&m, 0xFFu, req, sizeof(req), adu, sizeof(adu));
    CHECK(n == 12u && adu[2] == 0u && adu[3] == 0u && adu[5] == 6u && adu[6] == 0xFFu, "MBAP header");
    CHECK(bs_mb_init(&m, &s, "modbus-xyz") == BS_E_UNSUPPORTED, "unknown protocol refused");
}

static void test_json(void)
{
    size_t pos;
    bs_json_t *j;
    char deep[64];
    int i;
    const char *doc = "{\"a\": [1, 2, {\"b\": \"x\\u0041\"}], \"c\": true}";
    j = bs_json_parse(doc, strlen(doc), &pos);
    CHECK(j != NULL, "JSON parse");
    CHECK(j != NULL && bs_json_get(j, "c") != NULL && bs_json_get(j, "c")->boolean == 1, "JSON bool");
    CHECK(j != NULL && strcmp(bs_json_get(j, "a")->child->next->next->child->str, "xA") == 0, "JSON \\u escape");
    bs_json_free(j);
    CHECK(bs_json_parse("{\"a\": }", 7u, &pos) == NULL, "JSON error rejected");
    CHECK(bs_json_parse("{\"a\": 1} x", 10u, &pos) == NULL, "JSON trailing garbage rejected");
    for (i = 0; i < 20; i++) deep[i] = '[';
    for (i = 20; i < 40; i++) deep[i] = ']';
    CHECK(bs_json_parse(deep, 40u, &pos) == NULL, "JSON depth limit");
}

static void test_dut(void)
{
    bs_dut_t a, b;
    char buf[8192], err[128];
    int n;
    bs_dut_defaults(&a, "modbus-rtu");
    snprintf(a.name, sizeof(a.name), "Bench \"board\" A");
    bs_dut_set_port(&a, "macos", "/dev/cu.usbserial-X");
    bs_dut_set_port(&a, "linux", "/dev/ttyUSB0");
    bs_dut_set_port(&a, "windows", "COM5");
    a.unit_id = 2u;
    a.word_order = BS_WO_CDAB;
    a.n_regs = 1;
    snprintf(a.regs[0].name, sizeof(a.regs[0].name), "frequency CH1");
    a.regs[0].address = 51u;
    a.regs[0].type = BS_T_U16;
    a.regs[0].scale = 0.1;
    snprintf(a.regs[0].unit, sizeof(a.regs[0].unit), "Hz");
    n = bs_dut_to_json(&a, buf, sizeof(buf));
    CHECK(n > 0, "device to JSON");
    CHECK(bs_dut_from_json(&b, buf, (size_t)n, err, sizeof(err)) == BS_OK, "device from JSON");
    CHECK(strcmp(a.name, b.name) == 0, "name with quotes survives");
    CHECK(strcmp(bs_dut_port(&b, "windows"), "COM5") == 0 && strcmp(bs_dut_port(&b, "macos"), "/dev/cu.usbserial-X") == 0, "port per OS");
    CHECK(b.unit_id == 2u && b.word_order == BS_WO_CDAB && b.parity == 'E', "conventions");
    CHECK(b.n_regs == 1 && b.regs[0].address == 51u && fabs(b.regs[0].scale - 0.1) < 1e-12, "register map");
    CHECK(bs_dut_from_json(&b, "{\"format\":\"other/9\"}", 20u, err, sizeof(err)) == BS_E_FORMAT, "foreign format refused");
    bs_dut_file_name("Bench board A / v2", err, sizeof(err));
    CHECK(strcmp(err, "bench-board-a-v2.json") == 0, "safe file name");
    bs_dut_file_name("../../etc/passwd", err, sizeof(err));
    CHECK(strchr(err, '/') == NULL && strchr(err, '.') == strrchr(err, '.'), "no path traversal in file name");
}

static void test_catalog(void)
{
    const bs_protocol_desc_t *p[8];
    const bs_medium_desc_t *m[8];
    size_t n = bs_cat_protocols("modbus", p, 8u);
    CHECK(n == 3u, "three Modbus protocols");
    CHECK(bs_cat_media(bs_cat_protocol("modbus-tcp"), m, 8u) == 4u, "TCP media: Ethernet, T1L, T1S, T1M");
    CHECK(bs_cat_medium("10base-t1s") != NULL && bs_cat_medium("10base-t1s")->source != NULL, "T1S has a source");
    CHECK(bs_cat_family("can") != NULL && bs_cat_family("can")->available == 0, "CAN planned");
}

static void test_update(void)
{
    char h[65];
    bs_upd_info_t u;
    char err[200];
    const char *ok =
        "{\"format\":\"bussola-release/1\",\"version\":\"0.3.1\",\"notes\":\"fixes\","
        "\"targets\":{\"windows-x64\":{\"files\":[{\"name\":\"Bussola-0.3.1-windows-x64.exe\","
        "\"install_as\":\"Bussola.exe\",\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\"}]}}}";
    const char *bad_name =
        "{\"format\":\"bussola-release/1\",\"version\":\"0.3.1\",\"targets\":{\"windows-x64\":{\"files\":"
        "[{\"name\":\"../evil.exe\",\"install_as\":\"Bussola.exe\",\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\"}]}}}";
    const char *bad_target =
        "{\"format\":\"bussola-release/1\",\"version\":\"0.3.1\",\"targets\":{\"windows-x64\":{\"files\":"
        "[{\"name\":\"x.exe\",\"install_as\":\"C:\\\\Windows\\\\x.exe\",\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\"}]}}}";
    /* FIPS 180-4 examples */
    bs_sha256_hex("abc", 3u, h);
    CHECK(strcmp(h, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0, "SHA-256 of abc");
    bs_sha256_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56u, h);
    CHECK(strcmp(h, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0, "SHA-256 of the 448-bit message");
    bs_sha256_hex("", 0u, h);
    CHECK(strcmp(h, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0, "SHA-256 of nothing");
    CHECK(bs_upd_compare("0.10.0", "0.9.9") > 0, "0.10.0 is newer than 0.9.9");
    CHECK(bs_upd_compare("0.2.0", "0.2.0") == 0, "same version");
    CHECK(bs_upd_compare("0.2", "0.2.1") < 0, "0.2 is older than 0.2.1");
    CHECK(bs_upd_parse(ok, strlen(ok), "windows-x64", &u, err, sizeof(err)) == 0 && u.n_files == 1 &&
          strcmp(u.files[0].url, "https://github.com/" BS_UPD_REPO "/releases/download/v0.3.1/Bussola-0.3.1-windows-x64.exe") == 0,
          "manifest parsed, address built from the fixed repository");
    CHECK(bs_upd_parse(ok, strlen(ok), "macos-arm64", &u, err, sizeof(err)) != 0, "missing target refused");
    CHECK(bs_upd_parse(bad_name, strlen(bad_name), "windows-x64", &u, err, sizeof(err)) != 0, "file name with a path refused");
    CHECK(bs_upd_parse(bad_target, strlen(bad_target), "windows-x64", &u, err, sizeof(err)) != 0, "install location outside the program refused");
}

int main(void)
{
    test_crc();
    test_lrc();
    test_values();
    test_framing();
    test_json();
    test_dut();
    test_catalog();
    test_update();
    printf("%d checks, %d failures\n", checks, failures);
    if (failures == 0) printf("all tests passed\n");
    return failures == 0 ? 0 : 1;
}
