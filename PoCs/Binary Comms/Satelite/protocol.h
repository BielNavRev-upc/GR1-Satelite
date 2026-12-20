#ifndef PROTOCOL_H
#define PROTOCOL_H

// ============================================================
//  Shared binary protocol definitions (PoC)
//  Record layout on the air:  [ID][payload...][checksum]
//  Checksum = sum of payload bytes, mod 256 (same algorithm
//  as the old text calculateChecksum, now over raw bytes).
//  NOTE: copy this file into BOTH sketch folders.
// ============================================================

// ---- Turn token (binary version of the old text "0:EoT") ----
// Layout: [0x00][checksum]  -- empty payload, so checksum = 0
#define REC_ID_EOT     0x00
#define REC_EOT_TOTAL  2               // ID + checksum

// ---- DHT sensor record (binary version of "2:t;h;cs") ----
// Layout: [0x02][status][temp_lo][temp_hi][humi_lo][humi_hi][checksum]
//   status : 0 = OK, 1 = read failed, 2 = out of range
//   temp   : int16, scaled x10  (23.5 C -> 235)   little-endian
//   humi   : uint16, scaled x10 (56.0 %  -> 560)  little-endian
// On error the payload bytes are sent as zeros but the record
// keeps its fixed length, so framing never changes.
#define REC_ID_DHT     0x02
#define REC_DHT_LEN    5               // payload bytes (after the ID)
#define REC_DHT_TOTAL  7               // ID + payload + checksum

#define DHT_STATUS_OK         0
#define DHT_STATUS_READ_FAIL  1
#define DHT_STATUS_OUT_RANGE  2

#endif
