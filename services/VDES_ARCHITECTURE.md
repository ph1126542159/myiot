# VDES Bundle source layout

`VDESCommon` is a normal shared library, not an OSP Bundle. It owns only the
stable service contract, the `FrameV2` DDS/CDR contract, adjacent-layer topic
routing and the shared Bundle lifecycle helper.

Each protocol layer is a separate source directory and produces exactly one
replaceable OSP Bundle:

| Source directory | Bundle symbolic name | Layer implementation |
| --- | --- | --- |
| `VDESGateway` | `io.jnvdes100a.vdes.gateway` | `GatewayService` |
| `VDESApplication` | `io.jnvdes100a.vdes.application` | `ApplicationService` |
| `VDESTransport` | `io.jnvdes100a.vdes.transport` | `TransportService` |
| `VDESNetwork` | `io.jnvdes100a.vdes.network` | `NetworkService` |
| `VDESLME` | `io.jnvdes100a.vdes.lme` | `LmeService` |
| `VDESDLS` | `io.jnvdes100a.vdes.dls` | `DlsService` |
| `VDESMAC` | `io.jnvdes100a.vdes.mac` | `MacService` |

Downlink routing is Gateway -> Application -> Transport -> Network -> LME ->
DLS -> MAC. Uplink routing is the reverse. Concrete C++ layer classes never
call one another and only exchange `FrameV2` samples through Fast-DDS domain
42, so one layer Bundle can be replaced without relinking the other six.

## Implemented protocol core (0.3.0)

- Gateway: IEC 61162 checksum validation, AIVDM/AIVDO six-bit armoring and
  bounded, out-of-order multi-fragment assembly/encoding.
- Application: common AIS header parsing and ITU-R M.1371 field decoding for
  Class A position reports (Messages 1/2/3), static/voyage data (Message 5),
  addressed/broadcast binary data (Messages 6/8), binary/safety
  acknowledgements (Messages 7/13), addressed/broadcast safety text (Messages
  12/14), SAR aircraft reports (Message 9), UTC inquiry/response (Messages
  10/11, with Message 4 sharing the response layout), interrogation (Message
  15), assigned-mode commands (Message 16), DGNSS broadcasts including M.823
  correction words (Message 17), Class B position reports (Message 18), legacy
  extended Class B reports (Message 19), FATDMA data-link management (Message
  20), AtoN status and extended names (Message 21), broadcast/addressed channel
  management (Message 22), regional group assignments (Message 23) and Class B
  static data parts A/B (Message 24), flexible single/multiple-slot binary data
  (Messages 25/26), satellite position reports (Message 27), and the M.1371-6
  single-slot AtoN report (Message 28), plus AIS/ASM/VDE family classification.
  Binary application payloads retain DAC, FI and exact valid bit count.
- ASM application: M.2092-2 Messages 0-4 and 6 data layouts with 4-bit message
  ID, retransmit/repeat indicators, 6-bit session ID, 32-bit source/destination
  IDs, exact Data Count, DAC/FI, geographical multicast area and optional
  38-bit MITDMA state; Message 5 acknowledgement with NACK mask, coding-rate
  request and channel quality indicator; Message 7 data-link management with
  eight channel/offset/slot/timeout/increment reservation blocks.
- Transport: bounded segmentation, out-of-order reassembly, duplicate
  suppression, stale assembly expiry, ACK/NACK control frames, timeout retry,
  retry exhaustion and delivered/failed session states.
- Network: AIS/ASM/VDE priority assignment, A/B channel load selection,
  contiguous-slot search and congestion rejection. Authenticated VDE-TER
  runtime maps restrict VDE scheduling to bulletin-defined data slots.
- LME: six independent 2250-slot tables, documented owner/timeout state,
  circular reservation and per-frame timeout aging; candidate generation
  excludes non-data slots from an applied VDE-TER bulletin.
- DLS: AIS HDLC flag/FCS-16/bit stuffing, ASM/VDE CRC-32 framing, and M.2092-2
  Link ID `(32,6)` first-order Reed-Muller coding, scrambling and up-to-seven
  bit nearest-codeword correction. VDE-TER implements the complete Table 35
  message set (Types 0, 4, 13, 20-22, 74-76, 81, 90, 92 and 93), strict
  big-endian length validation, multi-message packets and padding. Terrestrial
  bulletin payloads cover Tables 43/44/47/48, including physical channels,
  six TDMA logical-channel lists, service area, certificate fingerprint and
  authentication bytes; Messages 20/21/22 are reassembled with identity,
  version, fragment-order and timeout checks. An injected authentication
  provider must approve the signed bytes, certificate fingerprint and
  authentication sequence before a runtime slot map can be generated. The PKI
  adapter resolves the six-byte fingerprint through a product certificate
  store and delegates signature verification to a configured crypto backend.
  Authenticated future versions are retained; selection applies UTC start and
  expiry, lowest numeric priority, newest start time and highest version.
  Messages 74/75/76 are reassembled by source/destination/session with 8-bit
  fragment-number wrap and duplicate validation. Message 13 masks cover the
  third-last, second-last and latest TDMA frame; only missing fragments are
  retransmitted. DLS emits ACK/NACK downward and delivers completed session
  payload upward.
  Resource control implements Message 90 request retries, Message 4 allocation
  and de-allocation, TDMA-frame-delayed activation, configurable inactivity
  timeout and Message 13 end-delivery completion. DLS starts and advances this
  controller on real VDE control traffic and emits due retries downward.
- MAC: independent SOTDMA, ITDMA, RATDMA, FATDMA and CSTDMA scheduling paths;
  VDE scheduled access and random access use separate bulletin slot masks.

`JNVDES100A_VDES_PROTOCOL_TESTS` verifies these algorithms on the ARM64 target
ABI. `JNVDES100A_VDES_DDS_SMOKE` verifies the Fast-DDS transport used between
Bundles. `JNVDES100A_VDES_PIPELINE_TESTS` sends a 300-byte multipart AIVDM
payload down all seven real Service implementations, loops generated air
frames back at MAC and verifies byte-identical IEC 61162 output. It also sends
a multi-segment VDE-TER acknowledged short message through all seven services,
including DLS CRC-32, and an ASM application message through the same route;
both are verified byte-for-byte and field-for-field after loopback. The
`test-running-bundles-qemu.sh` acceptance script also verifies that macchina
loads nine OSP bundles and that all seven VDES Bundles reach Active state.

All VDES Bundles link the installed `libJNVDES100A_VDES_Common.so`. This gives
the macchina process one shared Fast-DDS DomainParticipant while each Bundle
retains separate readers, writers and replaceable Service code.

This is an executable design-document baseline, not yet a standards-conformance
claim. The M.1371-6 AIS message field layer is implemented through Message 28.
M.2092-2 ASM Messages 0-7, Link ID channel coding, the VDE-TER message set,
terrestrial bulletin-board payload/reassembly and authenticated runtime slot-map
application are implemented. The PKI/certificate-store integration boundary is
implemented but requires product certificates and a crypto backend. Product-
deployment timeout/retry values and PL-backed slot timing remain integration work.
The current MAC/LME clock is a logical slot clock and does not access PS/PL
drivers.
