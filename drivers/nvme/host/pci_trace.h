/* SPDX-License-Identifier: GPL-2.0 */
/*
 * NVMe PCI relay-based I/O tracing — binary record format.
 *
 * This header is designed to be included by both kernel (pci.c) and
 * userspace parsers.  All multi-byte fields are little-endian.
 *
 * Record layout:
 *   Every record begins with struct nvme_trace_hdr (24 bytes).
 *   For NVME_TRACE_SUBMIT the fixed struct nvme_trace_submit follows,
 *   then nr_entries variable-length PRP (__le64) or SGL descriptor entries.
 *   For NVME_TRACE_COMPLETE the fixed struct nvme_trace_complete follows.
 *
 * Framing: use hdr.len to skip to the next record.  hdr.magic provides a
 * sanity check against partial reads and buffer wrap artefacts.
 */
#ifndef _NVME_PCI_TRACE_H
#define _NVME_PCI_TRACE_H

#ifdef __KERNEL__
#include <linux/types.h>
#else
#include <stdint.h>
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef uint16_t __le16;
typedef uint32_t __le32;
typedef uint64_t __le64;
#endif

#define NVME_TRACE_MAGIC   0x4E564D45U  /* "NVME" */
#define NVME_TRACE_VERSION 1

enum nvme_trace_type {
	NVME_TRACE_SUBMIT   = 0,
	NVME_TRACE_COMPLETE = 1,
};

/*
 * Common record header — 24 bytes.
 * Present at the start of every record.
 */
struct nvme_trace_hdr {
	__le32 magic;         /* NVME_TRACE_MAGIC */
	u8     version;       /* NVME_TRACE_VERSION */
	u8     type;          /* enum nvme_trace_type */
	__le16 len;           /* total record length in bytes (incl. header) */
	__le64 timestamp_ns;  /* ktime_get_ns() captured at hook entry */
	__le32 seq;           /* per-device monotonic counter */
	u8     ctrl_id;       /* nvme_ctrl.instance */
	u8     qid;           /* submission/completion queue ID, 0 = admin */
	__le16 cid;           /* command ID from SQE / CQE */
} __attribute__((__packed__));

/*
 * Submission record — fixed part is 100 bytes, followed by nr_entries
 * variable-length data:
 *   PRP mode: nr_entries × sizeof(__le64) bytes of PRP list entries
 *   SGL mode: nr_entries × sizeof(struct nvme_trace_sgl_desc) bytes
 *
 * The complete 64-byte SQE is embedded verbatim so the dptr (prp1/prp2
 * or sgl) is always present, even for single-segment transfers where
 * nr_entries is zero.
 */
struct nvme_trace_submit {
	struct nvme_trace_hdr hdr;
	u8     sqe[64];        /* raw Submission Queue Entry */
	__le32 data_len;       /* total data transfer length (iod->total_len) */
	__le32 meta_len;       /* metadata length (iod->meta_total_len), 0 if none */
	u8     use_sgl;        /* 0 = PRP mode, 1 = SGL mode */
	u8     single_segment; /* 1 if IOD_SINGLE_SEGMENT (no descriptor pages) */
	__le16 nr_entries;     /* entries following this struct */
	/* variable tail: nr_entries × 8 B (PRP) or nr_entries × 16 B (SGL) */
} __attribute__((__packed__));

/* SGL descriptor as captured from iod->descriptors[] */
struct nvme_trace_sgl_desc {
	__le64 addr;
	__le32 length;
	u8     reserved[3];
	u8     type;
} __attribute__((__packed__));

/*
 * Completion record — fixed size 40 bytes.
 */
struct nvme_trace_complete {
	struct nvme_trace_hdr hdr;
	__le64 result;     /* union nvme_result cast to u64 */
	__le16 sq_head;    /* CQE dw2 sq_head */
	__le16 sq_id;      /* CQE dw2 sq_id */
	__le16 status;     /* CQE dw3 status */
	u8     retries;    /* nvme_req(req)->retries */
	u8     pad;
} __attribute__((__packed__));

#endif /* _NVME_PCI_TRACE_H */
