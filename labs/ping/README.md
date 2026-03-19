### Project Ping: Bare-Metal Networking Stack

This project involves building a functional, bidirectional ping utility from the ground up on the Raspberry Pi. We are bypassing existing operating systems to interface directly with hardware registers using SPI and an external Ethernet controller. Our goal is to transform our bare-metal kernel into a networked system by implementing the driver, protocol, and integration layers.

---

### Project Phases

Phase 1: Hardware Driver Layer
* We will establish communication between the Pi and the Ethernet controller. 
* We need to write an SPI driver for the Broadcom SPI0 peripheral using MMIO techniques from our previous work in the UART and GPIO labs. 
* Using the patterns from our networking lab, we will implement the device driver logic to manipulate the Ethernet chip's registers. 
* This will be built from scratch.

Phase 2: Protocol Layer
* We will teach the Pi how to format data for network communication. 
* This includes implementing Ethernet framing to wrap data in MAC addresses. 
* We will build an ARP state machine to translate IP addresses into MAC addresses. 
* This layer will be built from scratch using the packet structures we were introduced to in our earlier networking work.

Phase 3: Integration Layer
* We will ensure the Pi can process network traffic in the background without blocking the CPU. 
* We will reuse the exception vector table from our interrupts lab and the device-specific logic from our device interrupts lab to handle incoming packets. 
* We will utilize our preemptive scheduler to run the stack as a separate thread, fulfilling the requirement for an integrated OS component.

---

### Component Reuse

We are linking against our existing library and utilizing several components from our previous lab work:
* We will use our UART driver for all console debugging and packet dumps.
* We will use our GPIO driver to configure SPI pins and the interrupt line.
* We will use our interrupt controller to manage hardware signals from the Ethernet chip.
* We will use our threads and preemption package to manage concurrency.

---

### Implementation Plan

1. We will connect the ENC28J60 module to the Pi using the standard SPI pins.
2. We will use our existing Makefile structure to link our new code with the library.
3. We will validate the stack by ensuring the Pi successfully responds to ICMP echo requests from an external machine.

---

### Hardware

- **Raspberry Pi Zero** — bare-metal target (no OS), using the Parthiv board from class
- **ENC28J60 Ethernet module** — SPI-based standalone Ethernet controller
- **3× LEDs** — RX, TX, and thread visualization
- **Ethernet cable** — connects the ENC28J60
- **Jumper wires** — SPI bus, interrupt line, and LED connections
- **Router or Adapter** — need to connect to router or use a ethernet-usbC adapter to connect to laptop

---

### Phase 1: Hardware Driver Layer — Implementation Details

We connected the ENC28J60 Ethernet controller to the Pi Zero over SPI0 using five wires:

```
  Pi Zero (GPIO)              ENC28J60 Module
  ─────────────              ───────────────
  GPIO 10 (MOSI)  ────────►  SI   (Serial In)
  GPIO  9 (MISO)  ◄────────  SO   (Serial Out)
  GPIO 11 (SCLK)  ────────►  SCK  (Serial Clock)
  GPIO  8 (CE0)   ────────►  CS   (Chip Select)
  3.3V            ────────►  VCC
  GND             ────────►  GND
```

The ENC28J60 communicates entirely through a command-based SPI protocol. Every transaction begins with an opcode byte that tells the chip what operation we want (read register, write register, bit set/clear, or buffer read/write). On top of this, the chip organizes its registers into four banks — since only 5 bits of the opcode are available for addressing, we must switch banks by writing to the shared ECON1 register before accessing a register in a different bank.

Our implementation is split across two files:

**`enc.h`** — register definitions and driver interface. We pack each register's bank number and address into a single byte using a macro (`ENC_BANK`), and tag MAC/MII registers with a high bit (`ENC_MAC_MII`) so our read function knows to expect a dummy byte. The header also defines the 8KB SRAM partitioning (6.5KB for RX, 1.5KB for TX) and all bit masks used during initialization.

**`enc.c`** — driver logic, structured in layers:

```
┌─────────────────────────────────────────────┐
│              enc_send / enc_recv            │  Frame-level TX/RX
├─────────────────────────────────────────────┤
│         enc_write_buf / enc_read_buf        │  Buffer memory access
├─────────────────────────────────────────────┤
│   enc_rcr / enc_wcr / enc_bfs / enc_bfc     │  Register read/write
├─────────────────────────────────────────────┤
│              enc_bank_sel                   │  Bank switching
├─────────────────────────────────────────────┤
│           spi_n_transfer (staff)            │  Raw SPI transactions
└─────────────────────────────────────────────┘
```

The initialization sequence follows the datasheet (Sections 6.1–6.5): soft reset, wait for oscillator, configure RX/TX buffer boundaries, set receive filters (unicast + broadcast + CRC check), configure the MAC layer (auto-pad, auto-CRC, inter-packet gaps), program our MAC address, and enable reception.

We validated the driver with four test programs:
- **test-init** — reads back the silicon revision and critical register values to confirm SPI communication works.
- **test-send** — builds a minimal broadcast Ethernet frame and transmits it.
- **test-recv** — listens for 5 seconds and prints any broadcast packets received from the LAN.
- **test-txrx** — exercises both paths end-to-end in a single run.


### Phase 2: Protocol Layer — Implementation Details

We implemented four network protocols as packed C structs and handlers, layered on top of the Phase 1 driver:

```
┌─────────────────────────────────────────────┐
│             net_poll (dispatch)             │  Main entry point
├─────────────────────────────────────────────┤
│   net_handle_arp / net_handle_ip            │  Protocol handlers
├─────────────────────────────────────────────┤
│           net_handle_icmp                   │  Echo reply logic
├─────────────────────────────────────────────┤
│     net_send_eth / ip_checksum              │  Framing + checksum
├─────────────────────────────────────────────┤
│          enc_send / enc_recv                │  Phase 1 driver
└─────────────────────────────────────────────┘
```

The protocol stack processes incoming frames through a layered dispatch chain: `net_poll` reads a frame from the enc, checks the Ethertype, and dispatches to `net_handle_arp` (for ARP requests) or `net_handle_ip` (for IP packets). IP packets carrying ICMP are forwarded to `net_handle_icmp`, which builds an echo reply with swapped addresses and recomputed checksums.

Our implementation is split across two files:

**`net.h`** — packed struct definitions for Ethernet (14 bytes), ARP (28 bytes), IPv4 (20 bytes), and ICMP (8 bytes) headers, plus byte-order helpers (`htons`/`ntohs`) to convert between the Pi's little-endian format and the wire's big-endian format. Also defines the `net_t` struct that holds our MAC and IP identity.

**`net.c`** — protocol handling logic. The ARP handler checks if a request targets our IP and replies with our MAC. The ICMP handler copies the echo request payload into a reply, swaps source/destination in both the IP and Ethernet headers, and recomputes the IP and ICMP checksums using the ones' complement algorithm from RFC 791.

Key networking concepts we dealt with:
- **Subnet matching** — the Pi's static IP must be on the same subnet as the device sending pings, otherwise ARP broadcasts never reach it.
- **Byte order** — all multi-byte fields on the wire are big-endian, requiring conversion on every read and write.
- **Checksums** — both IP and ICMP headers require valid ones' complement checksums or the remote host silently drops the packet.

We validated the protocol layer with three test programs:
- **test-parse** — receives raw frames and prints their parsed Ethertype to confirm header parsing works.
- **test-arp** — handles only ARP requests, ignoring IP/ICMP, to isolate and verify address resolution.
- **test-ping** — runs the full stack in an infinite loop, successfully responding to pings from a laptop with 0% packet loss.


### Phase 3: Integration Layer — Implementation Details

We replaced the Phase 2 polling loop with an interrupt-driven, multi-threaded architecture that allows the Pi to handle network traffic concurrently with other tasks:

```
┌─────────────────────────────────────────────┐
│         rpi_thread_start (scheduler)        │  Runs all threads
├──────────────────┬──────────────────────────┤
│  blink_thread    │     net_thread           │  Cooperative threads
│  (GPIO LED)      │  (drains pkt_pending)    │
├──────────────────┴──────────────────────────┤
│         interrupt_vector (ISR)              │  Sets pkt_pending flag
├─────────────────────────────────────────────┤
│   ENC28J60 INT pin → GPIO 6  (falling edge) │  Hardware interrupt
├─────────────────────────────────────────────┤
│        Phase 2 protocol stack               │  ARP / IP / ICMP
├─────────────────────────────────────────────┤
│        Phase 1 driver (SPI + ENC)           │  Raw Ethernet I/O
└─────────────────────────────────────────────┘
```

The integration layer bridges hardware interrupts and cooperative threading. When the ENC28J60 receives a packet, it pulls its INT pin low, triggering a falling-edge GPIO interrupt on pin 6. The ISR sets a `volatile` flag (`pkt_pending`), and a dedicated network thread checks this flag on each scheduling round, draining all queued packets via `net_poll` before yielding.

Our implementation lives in a single file:

**`net-irqthread.c`** — defines the ISR (`interrupt_vector`), the network thread (`net_thread`), and the initialization function (`int_net_init`) that configures GPIO 6 as a falling-edge interrupt source, enables the ENC28J60's packet-receive interrupt bits (`EIE_INTIE | EIE_PKTIE`), and forks the network thread.

This phase reuses code from three previous labs — no new staff code beyond what Phase 1 already required:
- **Lab 4 (interrupts)** — `interrupts-asm.S` provides the interrupt vector table, `enable_interrupts`, and `disable_interrupts`.
- **Lab 5 (threads)** — `rpi-thread.c` and `rpi-thread-asm.S` provide `rpi_fork`, `rpi_yield`, and `rpi_thread_start`.
- **Lab 8 (device interrupts)** — `gpio-int.c` provides `gpio_int_falling_edge`, `gpio_event_detected`, and `gpio_event_clear`.

We validated the integration layer with two test programs:
- **test-singlethread** — runs only the network thread to verify interrupt-driven ping works identically to Phase 2's polling approach (0% loss, ~9ms latency).
- **test-multithread** — adds a second thread that blinks an LED on GPIO 20, proving concurrent operation: the LED blinks steadily at 1Hz while pings are answered simultaneously (0% loss, ~15ms latency).


### Demo: LED Pipeline Visualization

The top-level `ping-demo.c` ties all three phases together with a visual demo. Two LEDs show the packet's journey through the stack, while a third LED runs an independent breathing pattern to demonstrate concurrent threading:

```
  ping arrives         reply sent          independent thread
  ┌────────┐          ┌────────┐          ┌────────────┐
  │ LED_RX │  ────▶   │ LED_TX │          │ LED_THREAD │
  │ (GP12) │          │ (GP13) │          │   (GP20)   │
  └────────┘          └────────┘          └────────────┘
   net_poll           net_send_eth         blink_thread
```

The RX and TX LEDs are toggled via a `leds` flag passed to `net_init` — existing tests pass `0` and are unaffected. When enabled, broadcast traffic (ARP, mDNS) causes the RX LED to flicker steadily, and a ping triggers both RX and TX to flash in sequence.

The third LED runs in a separate cooperative thread with an accelerating/decelerating "breathing" pattern (20ms–700ms), visually proving that the network thread and blink thread run concurrently — something Phase 2's polling loop could never support.

Run with `make run` from `labs/ping/`. Verify with `ping <Pi's IP>` from any device on the same subnet.