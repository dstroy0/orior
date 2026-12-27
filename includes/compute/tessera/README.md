# tessera: submitting jobs and running the daemon

**Purpose:** how to start tessera's daemon, submit a device job to it, and read what it tells you back.

**Scope:** `includes/compute/tessera`: the daemon (`tessera_daemon_main.c`), the client calls (`tessera.h`,
`tessera_client_*.c`), and the suite in `utils/test/includes/compute/tessera/`. The theory (the accounting, backfill, the deadline heap) is in
[tessera_scheduler.md](https://github.com/dstroy0/orior/blob/main/theory/workbooks/engine/tessera_scheduler.md).

## What it does

One daemon runs for each device on a host. Every process that wants the device's memory submits a job to it and
declares how many bytes the job needs. The daemon measures what the process already holds on the device as it asks,
its **located** (its CUDA context, and anything it retained from an earlier job), and counts it beside the declaration.
It admits jobs while the bytes they have yet to find fit the device's measured headroom, and several run at once. It measures each running job's process by pid on every sweep. A job that grows
past its declaration retains running, and its client is told what it grew to. When a job is released, its measured
peak and run time are retained under its **owner** and its **signum**. The next job of that owner with that signum is
judged against that peak.

## Users

Tessera is the gate of the system's resources, and it gates each user within that user's own rights. It never
acts with more than the user whose process asks.

- **The user comes from the system.** As a process connects, the daemon reads its user from the kernel: the uid of
  the socket's peer on Linux (`SO_PEERCRED`), or the user of the pipe client's token on Windows. Windows reads the
  token as the daemon acts as the client for that one read, and the daemon stops at once. A daemon that cannot stop
  acting as the client ends. No frame names a user. The daemon keeps the user as the job's **owner**, a seal of the
  kind of name and the name.
- **A parent lends only to its own user.** A job that names a running job as its parent draws on that job's room
  only where both have one owner. A job of another user that names it waits for the device's own headroom.
- **A peak judges its own user's jobs.** A finished job's peak and run time are retained under its owner and its
  signum. Another user's job of the same signum is judged on its own declaration.
- **The daemon sets its own idle time.** It is `--idle`, and no job changes it.
- **The daemon runs nothing for a peer, and touches no path that a peer names.** `tessera_run` runs its command in
  its own process, as its own user. The daemon writes only its own lock, history and tickets, under its own root.

## Building

```bash
bash utils/test/includes/compute/tessera/run.sh
```

This builds and runs the whole suite, and builds the daemon into the run's build directory as
`tessera_daemon.exe` (Windows) or `tessera_daemon` (Linux). Run on Windows with an RTX 3070:

| test | what it proves | result |
|---|---|---|
| `tessera_ledger_test` | the accounting, the located beside the declaration, backfill with the head retained, the deadline heap | 0 failed (8 located cases) |
| `tessera_frame_test` | the 128-byte frame, round trips and errored corruptions | 0 failed |
| `tessera_measure_test` | device bytes by pid (the PDH counter under WDDM) | 0 failed |
| `tessera_job_test` | the client against the built daemon, every path below | 25 checks, 0 failed |
| `tessera_run_test.sh` | host jobs through `tessera_run` (below): the exit code passed on, the command on the jobs' processors at below normal priority, its processors measured, a job waiting for one that holds them all, two that fit at once, the errors, a command watched by a child (confirmed, a parent killed, on Linux a parent stopped, no launch record) | 14 checks, 0 failed on Windows; 15 on Linux |

The run is apart from the system's daemon. `run.sh` writes the run's endpoint into a header of the run, which its
build reads (`TESSERA_TEST_ENDPOINT`). It then starts the daemon that it built there, with a folder of the run
(`--state`). The
user's own folder of tessera is a folder of the run too (`XDG_STATE_HOME`). The job test, the host test and the check of
the daemon reach that daemon alone, and the run stops it as it ends.

A client links `tessera_client_*.c`, `tessera_paths.c`, `tessera_frame.c`, `tessera_self.c`, the platform's
`*_tessera_link.c` and MMgr's line (`verba_scribo/verba_linea.h`). The daemon also links `tessera_ledger.c`,
`tessera_measure.c`, the platform's `*_tessera_measure.c` and `*_tessera_serve.c`, and obsignatio
(`includes/codecs/obsignatio/obsignatio_*.cu`), and `pdh` on Windows. On Linux both link `-ldl -lpthread`. It uses obsignatio's host seal (`obsignatio_seal`, `obsignatio_seal_verify`), and it never makes a CUDA
context of its own.

Tessera builds on a part with no CUDA toolchain too, the Raspberry Pi first: a run there is a tessera job as it is
here. Where `nvcc` is not on the path, `utils/test/includes/compute/tessera/run.sh` compiles obsignatio_*.cu as C++ (its kernels and the calls that
launch them are left out, and a request for device memory errors) and links with `c++`. It builds and tests the
ledger, the frame, the daemon and tessera_run, and does not build the measure and job tests, which take device
memory. On a Raspberry Pi 5 (Linux aarch64, 4 cores, two retained for the desktop and 2 given to jobs):
every test exited 0, and the tessera_run test gave 15 checks, 0 failed.

## Two tesseras

There are two tesseras, and they make the same decisions. The ledger's decisions (submit, admit, measure, release,
the deadlines, the retained peaks) are one source, `tessera_ledger_core.h`, which C11 compiles for the host and nvcc for
both the host and the device. The daemon's ledger (`tessera_ledger.c`) grows its rooms and then runs the core. The
daemon stays as it is: it builds with no CUDA toolchain and makes no CUDA context. The device's tessera
(`tessera_device.h`, `tessera.cu`) positions a ledger in the device's memory, and one thread makes a list of calls
(`TesseraCall`) in order, each answered (`TesseraAnswer`). A call that could add more than the ledger's rooms hold errors before it changes anything. The host grows the rooms on the device, and the run goes on from that call.
The device's tessera builds only where `nvcc` is.

`utils/test/includes/compute/tessera/tessera_test.sh` holds the two to each other. It makes one seeded stream of calls of each
tessera, round by round: every answer must be the host's field for field, and the ledger each is left with must be
the host's. The device's ledger starts with rooms of one, and that makes it grow. The test is a job on the device's
tessera daemon. It is written and has not been built or run.

## Starting the daemon

**No client starts it.** The system has one daemon, and its service starts it. On Linux systemd's socket starts it, on
macOS launchd's socket, and on Windows the service manager (see **Service files**). Every client connects to the one
endpoint. Where no one installed the service, a client finds no daemon there, and errs. On Linux and macOS the daemon
ends itself once it has had no job for its idle time, and the next connection starts it again. On Windows it runs from
the start of the system.

To start it by hand, as the service does:

```
tessera_daemon [--service] --idle <microseconds|never> --state <folder>
```

- `--idle`: how long the daemon waits with no job before it exits, or `never`. No job changes it.
- `--service`, first, on Windows alone: the service manager started the daemon, and the daemon answers it.
- `--state`: the daemon's own folder: its lock, its history and its tickets. The service gives it `/var/lib/tessera`.

Only one daemon runs. On Windows a second daemon's pipe fails at birth (`FILE_FLAG_FIRST_PIPE_INSTANCE`). On Linux a
second daemon can't take the lock file.

**A stop is graceful.** SIGTERM or SIGINT asks the daemon to stop on Linux and macOS, and the service manager's stop
asks it on Windows. From then on it admits no new job and takes no new connection. A client that asks then errs. The
jobs that it holds run on, and it admits those that wait as room frees. It ends once it holds no job and each peer
that stays has its last answer. A peer that keeps its connection with no job does not hold the stop.

On the Pi a job of 6 s ran to its end under a stop that came 1 s in. The stop waited 5.1 s, and the daemon refused a
job that asked during the wait.

## Where it lives

| | Windows | Linux | macOS |
|---|---|---|---|
| endpoint | `\\.\pipe\tessera` | `/run/tessera/tessera.sock` | `/private/var/tessera/tessera.sock` |
| the daemon's folder | its `--state`, `%ProgramData%\tessera` from its service | its `--state`, `/var/lib/tessera` from its service | its `--state`, `/private/var/db/tessera` from its service |
| the daemon's tickets | `<daemon's folder>\<uuid>\lostandfound\<identity>-<signum>\ticket` | `<daemon's folder>/<uuid>/lostandfound/<identity>-<signum>/ticket` | as Linux |
| a user's own folder | `%LOCALAPPDATA%\tessera` | `$XDG_STATE_HOME/tessera`, else `$HOME/.local/state/tessera` | as Linux |
| a lost job's saved work | `<user's folder>\<uuid>\lostandfound\<identity>-<signum>\` | `<user's folder>/<uuid>/lostandfound/<identity>-<signum>/` | as Linux |

The endpoint is fixed, and every client knows it before anything else. A build of a test names its own endpoint in a
header of its run (`TESSERA_TEST_ENDPOINT`), apart from the system's. The daemon's folder holds its lock, its history
and its tickets, and no user writes it. A user's own folder holds the work that the user's lost jobs saved, and the
records of `tessera_run`, and the daemon never writes it.

**The client checks the daemon.** Before its first frame, a client checks that the daemon at the endpoint is the
system's (`tessera_daemon_trusted`). On Linux and macOS the endpoint's folder is the daemon's. The process at the
far end of the socket runs as the folder's owner, and no other user writes the folder. Root or the client's own user
alone writes the folder above it. Under systemd root makes the folder and the socket, and the far end reports root.

On Windows LocalService, or the client's own user, owns the pipe. A pipe's owner is the owner that the token of its
maker gives. Only a process with the right to restore files sets another. The daemon creates the
pipe's first instance, and the pipe's DACL lets no other user create one. A client reads the pipe's owner and no
process's token, which a user's client could not open for LocalService. A client that finds any of it otherwise sends
nothing, since a process that listened there first would else take the frames of every job.

macOS keeps the socket in `/private/var/tessera`, which the install makes as root's alone. `/var/run` will not do: the
group daemon writes it, and the system empties it at each start. A client checks the folder as `/private/var`, since
`/var` is a link.

**The history is sealed.** It opens with a 16-byte head: the name `tesshist`, then the number of its form, 2, in 8
bytes from the bottom. Then it holds every owner's peak and run time for each signum, one 80-byte record each: the
owner, the signum, the peak and the run time. A 32-byte seal over the head and the records ends it: obsignatio's
keyed BLAKE3 at the file level. The daemon writes it to `history.fresh` and renames it over `history`. A save that
fails is reported on the daemon's stderr with the path. On start the daemon errors on a history whose seal doesn't
hold, whose head is not of this form, whose length is not the head, whole records and the seal, or that has no seal
at all. A history of the form before owners has no head, and so errors. It
says so with the path and exits, and no job is admitted. A missing history is a fresh start. An errored history is
never rewritten: move it aside to start fresh, or put back a good copy.

**Tickets are sealed.** Each ticket in lost and found ends with a line `seal <64 hex digits>`, the same seal over
every byte above it. The daemon adds "precalc saved" to a ticket only when its seal holds, then seals it again.

## Submitting a job

Make the process's CUDA context before asking (`cudaFree(0)`). The daemon then measures it as located instead of
finding it later as growth:

```c
#include "tessera.h"

cudaFree(0);                          // the context, measured with the process as it asks
TesseraJobAsk ask = {0};
memcpy(ask.device, properties.uuid.bytes, TESSERA_DEVICE_BYTES);   // cudaGetDeviceProperties
memcpy(&ask.luid, properties.luid, sizeof(ask.luid));             // Windows; 0 elsewhere
ask.signum = request_signum;          // the BLAKE3 root of the job's request: same request, same signum
ask.declared = bytes_needed;          // what the job needs on top of what its process holds; 0 asks for nothing
ask.grace_microseconds = 2000000;   // how long it may wait withheld over budget before it is lost
ask.sweep_microseconds = 20000;       // how often its process is measured while it runs; must not be 0
ask.override_budget = 0;              // 1 admits it on its declaration even over its signum's peak
ask.waiting_microseconds = 0;         // how long it may wait to fit the headroom; 0 waits until it fits
ask.error = &error;

TesseraClient *client = NULL;
TesseraTicket ticket;
if (tessera_job_submit(&ask, &client, &ticket) == TESSERA_ERROR) { /* the error says why */ }
```

`tessera_job_submit` blocks until the daemon decides. The ticket then says which of three things happened.

| the ticket | what happened | what to do |
|---|---|---|
| `asked == 0`, `lost == 0` | **admitted.** `granted` is the bytes reserved for it, and `located` the bytes its process occupied as it asked, which `granted` includes | run the job, then release it |
| `asked == 1` | **withheld.** Its located and its declaration together pass its signum's last peak (`last_peak`). A job that declares 0 is never withheld | override it, or wait |
| `lost == 1` | **lost.** It was reserved past its grace time | retain its precalc in `lost_path`, then say so |

A job that doesn't fit the headroom yet waits inside the submit until it fits, with no ticket until then. An ask
with `waiting_microseconds` waits that long at max: past it the submit errs with `ticket.waited` at or past it, its
connection closes, and the daemon drops the job. A job with a signum never seen before is admitted on its
declaration over its located, and measured.

**Withheld.** If the job means to take more than last time, confirm it with `tessera_job_override(client, &ticket,
&error)`, which admits it on its declaration. Or wait with `tessera_job_wait(client, &ticket, &error)`: it
returns when the job is admitted or lost.

**Lost.** Write whatever the job had already worked out into `ticket.lost_path`, beside the ticket the daemon
wrote there. Then call `tessera_job_precalc_saved(client, &error)`, which releases the job and ends the client.
A later run can resume from that directory instead of starting over.

## Running and releasing

Once admitted, the job uses the device as it normally would. The daemon measures its process every
`sweep_microseconds`. If the job holds more than its reservation, the reservation grows to match and the client
is told. Growth never stops a running job, but nothing new is admitted while the device is overcommitted.

```c
tessera_job_release(client, &ticket, &error);   // ends the client
// ticket.granted   the reservation at the end
// ticket.last_peak the peak measured by its pid, retained under its signum
// ticket.grown_to  the largest size it was told it grew to (0 if it never outgrew its declaration)
```

If `last_peak` is larger than its located and `declared` together, the job underdeclared. Report it, and the next
declaration is right. Don't
use `grown_to` for that: a job whose reservation is already its retained peak is never told it grew, however far it
outruns its declaration.

If a process dies without releasing, its connection closes and the daemon sees it at once. The job's reservation
is freed and its ticket goes to lost and found. The periodic sweep catches the same thing if the close is missed,
and a pid reused by a new process is never taken for the old one.

## What the job test shows

`utils/test/includes/compute/tessera/tessera_job_test.cu` runs every path above against the real daemon, which `run.sh`
starts with a folder of the run (`--state`):

1. A new signum declaring 64 MiB is admitted with 64 MiB granted over its located, which was 24,576 bytes: the test
   makes no context before it asks. It then takes 256 MiB of device memory, and its release reports that it grew to
   412,254,208 bytes, with a peak of 412,254,208. That is the process's whole dedicated memory, CUDA context
   included. The test retains that memory to its end.
2. The same signum declaring four times that peak is withheld, and the ask names the retained peak. The override
   admits it on its declaration over its located, the memory it retained: 412,254,208 bytes.
3. Declaring exactly the retained peak is admitted at once, over its located.
4. Declaring four times the peak with no answer is withheld for its 0.4 s holding time, then lost. The ticket names
   its lost and found directory, and the precalc saved releases it. The ticket's seal holds with the note in it.
5. Once the daemon ended, the history it left is whole records and a seal. The test damages one byte of it,
   then cuts one byte off, then strips the seal. Each time the submit errors because no daemon starts on it.
   With the file restored, the daemon starts and the same signum over its peak is asked with the retained peak, and the
   history really was read.

The test runs in its own state directory (`run.sh` sets `XDG_STATE_HOME` to `<build>/state`), because part 5 damages
the history deliberately.

## The engine's runs

`track_driver` submits every run through tessera (`cell_tracking/src/track_driver/track_driver.cu`,
`run_job_submit`/`run_job_release`). `--ingest` is one job, and each `--run` part is one job:

- **Signum:** the host BLAKE3 of the part's name, a zero byte, then the effective .cfg.
- **Declaration:** what the part holds on the device for its largest sample (`run_job_lattice_bytes`). The lattice
  in 16-bit lanes as one cell with its header and its owner word, for every part but iapx-prove, which holds none.
  And, for every part that lifts or lowers a lattice (all but schedule and fingerprint), the tower's pool
  (`tower_reserve_bytes`: the coefficients and scratch as ints, 8 bytes a voxel), retained for the largest lattice.
  The crystal's code runs on the host and takes no device memory. The seal's passing buffers are left to the retained
  peak. The lanes come from the source's shape for ingest
  (`engine_source_lanes`, which reads no voxel), and from the `.iapx` head for every other part.
- **Located:** the driver makes its context before its first job, and each job is on it. The admitted line prints
  the located, and the release compares the peak against the located and the declaration together.
- **Daemon:** the system's, at its one endpoint. `build_driver.sh` builds `tessera_daemon` and publishes it beside
  the driver for an install of the service; the driver never starts it.
- **Times:** holding 2 s, sweep 20 ms, idle 5 s.
- **When withheld:** `--override` overrides; otherwise the job waits, is lost, and the part fails.
- **No daemon:** if the job can't be submitted, the part doesn't run.

Run on one sample (44b6_0113de3b) in a scratch set, with the daemon's real state:

| run | declared | peak measured |
|---|---|---|
| `--ingest` | 838,860,800 | 5,091,037,184 |
| `--run iapx-prove` | 838,860,800 | 3,962,761,216 |
| `--run iapx-prove` again | 838,860,800 | 3,958,566,912 |

The history holds both signa: the head, two records and the seal (208 bytes).

**A job is reserved the larger of its declaration and its signum's retained peak** (`tessera_ledger_wants`). Admission,
the head's shadow, the backfill's spare and the reservation all use the wanted bytes. A declaration over the retained
peak is withheld and asked. The ledger test checks it: declaring 100 under a retained peak of 450, the job waits while the
headroom is 300, and it is admitted with 450 reserved once the headroom is 500.

**The declaration is on what the process already holds.** The daemon measures the process as it
asks (by pid, or from the process's own report under WSL) and the job wants its located and its declaration
together, or its retained peak when that is more. The device's measured use already counts the located. Admission,
the head's shadow and the backfill weigh only what the job has yet to find: what it wants less its located. An
admitted job's use starts at its located until its first sweep, and the headroom owes the device only those bytes.
The withholding rule weighs the declaration alone against the retained peak, and that peak is the whole process's.
The ledger test checks it with a device of 1,000 bytes, 300 in use. A job located on 200 and declaring 650 wants 850,
more than the 700 free. But it has only 650 to find. It is admitted with 850 reserved, and the headroom left is 50.
Its peak of 900 is retained. The same signum located on 300 and declaring 650 is not withheld, and wants 950. Declaring 950
is withheld.

### The sims

Every sim that uses the device is one job too (`sims/cu/sim_job.cu`). It calls `sim_job_submit` before its first
device allocation, and `sim_close` releases the job:

- **Signum:** the sim's name and its arguments.
- **Declaration:** the buffers the sim names for itself, on top of its located: `sim_job_submit` makes the context
  before it asks, and prints the located when admitted.
- **Daemon:** the system's, at its one endpoint.
- **When withheld:** `TESSERA_OVERRIDE=1` admits a declaration over the retained peak.

Every sim that uses the device first checks that the machine has one (`platform_device_required`). On a machine
with none, as the Pi, it says so and runs no check. `povm_state`, `ka_psi`, `goodstein` and `omega_computer` never
touch the device and submit nothing, and they run on any machine. `pi_tower` uses the device and submits no job.
Each sim's count includes its two tessera checks:

| sim | declared | peak measured | checks |
|---|---|---|---|
| period_power | 262,144 | 145,915,904 | 601, 0 failed |
| nbody_lattice | 26,542,080 | 173,178,880 | 11, 0 failed |
| noise_floor | 9,142,272 | 187,858,944 | 13, 0 failed |
| root_universal | 339,510 | 152,207,360 | 1,270, 0 failed |
| fixed_pattern | 141,056 | 143,818,752 | 12, 0 failed |
| classify_reject_recover | 118,016 | 145,915,904 | 9, 0 failed |
| chaitin_omega (L 16, on the engine) | 30,256 | 286,425,088 | 16, 0 failed |

Nothing in the repository loads the engine DLL (`build_engine.sh` builds it and nothing calls it), and there is no
other caller to submit. `cell_tracking/src/cell_shift.c` runs on orior's engine instead of this one.

## Host jobs: the host's processors

A device of sixteen zero bytes names the host's processors (`tessera_device_names_host`). Its daemon admits processor
jobs as a device's daemon admits memory jobs, and counts in thousandths of one logical processor
(`TESSERA_HOST_PROCESSOR`). The ledger is the device's own: admission, backfill, the retained peak per signum, growth and
the sealed history are unchanged.

- **Capacity.** Every logical processor but those of the host's last two cores, which are retained for the desktop
  (`tessera_self_host_mask`). `TESSERA_HOST_RESERVED_CORES` changes the two, and one core is always left to jobs. The
  cores are read from `GetLogicalProcessorInformationEx` on Windows and from sysfs `thread_siblings` on Linux. On this
  machine (i7-5960X, 8 cores, 16 logical) that is logical 0 to 11, mask `0xfff`, 12,000 thousandths.
- **In use.** The running jobs' reports, summed. Nothing else on the host is counted: the desktop's work runs on the
  retained cores.
- **Measured.** Each job reports its own use (`tessera_job_report`), as a job under WSL reports its device bytes, and
  the daemon runs in reported mode. A host job is on nothing. A report's growth is told back, and the next report
  reads it: no telling waits in the pipe.

**`tessera_run`** (`tessera_run_*.c`) wraps any command in a host job:

```
tessera_run --processors <count> [--name <text>] [--child] -- <command> [arguments]
```

- **Signum:** the name, then every word of the command.
- **Declaration:** the count times 1,000, with `override_budget` set: a count past the signum's retained peak is not withheld
  for asking. The job still reserves its retained peak where that is more than the count, as every job does (a build
  declaring 1 reserved nvcc's measured 3.430 on its next run). Sweep 1 s. The daemon is the system's.
- **The command** starts once the job is admitted, pinned to the mask at below normal priority. On Windows it runs in a
  job object of its own (`JOB_OBJECT_LIMIT_AFFINITY`), created with `BELOW_NORMAL_PRIORITY_CLASS`, which every process
  it starts inherits. On Linux the child sets `sched_setaffinity` and at least nice 10 before its exec.
- **Its processors.** `$TESSERA_RUN_PROCESSORS` holds the whole processors in the job's reservation, at least 1, for
  the command and every process it starts: a command that runs workers starts that many.
- **Its program**, named with no folder, is found along `PATH` as the shell that started `tessera_run` finds it.
  `CreateProcess` alone looks in the system folders first, where `bash` is WSL's launcher: the tracker's first builds
  under `tessera_run` ran WSL's bash on a Windows path and exited 127.
- **Readings.** Each second it reports the command tree's processors: the job object's user and kernel time on
  Windows, or on Linux the ticks of the command and every process descended from it, read from `/proc`, over the wall
  time. The last reading counts when it spans half a sweep.
- **Exit.** The command's own code. 125 when `tessera_run` errors (its usage, more processors than the host gives
  jobs, no admission), 127 when the command does not start, 124 when a child ended the command for want of its parent
  (below). An interrupt or a hangup reaches the command; `tessera_run` waits for it to end, then releases.

`run.sh` publishes `tessera_run` and its daemon to `build/tessera_host/` once the host test holds. A copy that is
running is renamed aside first (`.replaced`): Windows lets a running program be renamed but not overwritten, and the
jobs already under it retain it. What the test printed, with the tracker's and the knee's builds
running beside it on the real host daemon:

| run | admitted after | processors reserved | peak |
|---|---|---|---|
| 2 threads for 1.5 s, exit 7 | 0.014 s | 2.000 of 12 | 1.997 |
| 1 thread, declaring all 12 | 0.000 s | 12.000 | 0.994 |
| 1 processor, started 0.5 s after it | 1.875 s | 1.000 | 0.000 (0.108 s, no whole reading) |
| 2 processors, then 2 more 0.5 s later | 0.000 s, 0.000 s | 2.000, 2.000 | 0.982, 0.000 |

### A child to watch the command

`--child`, and every WSL command, puts a second `tessera_run` (the child) between the job and its command. The
parent holds the ticket; the child runs the command and watches the parent. They share three records, named as a lost
ticket is, under the host's state: `<state>/children/<parent pid>-<signum>` then `.parent`, `.child` and `.log`.

1. **The launch is recorded first.** The parent makes its record and holds it open for its whole life, shared only for
   reading. It starts the child suspended (Windows) or waiting on a pipe (Linux), writes `launching <pid>`, then lets
   it run.
2. **The child says it lives and checks its pid.** It reads the launch record and writes `alive <pid>`. The parent
   records that pid (`launched <pid> child <pid>`): on one system only when it is the pid it launched, and across the
   VM the child's own. The child runs the command only once the record names its own pid, and a record naming another
   process leaves the command unrun (exit 125, logged). A child with no launch record runs nothing.
3. **Keepalive.** The parent rewrites its record every sweep with a keepalive one higher. The child writes its
   command's processor time and the wall time it read it at, on its own clock, every sweep.
4. **No keepalive: the child looks for the parent.** After 10 s with no keepalive (`TESSERA_RUN_SILENT_MS`) it tries to
   open the parent's record for writing. While the parent lives that errors: Windows errors on it by the record's
   sharing, from Windows or from inside WSL, and on Linux the parent holds a lock on it. Once the parent is gone the open
   succeeds, and the child ends the command at once. A parent that still holds its record but retains no keepalive for
   60 s (`TESSERA_RUN_UNRESPONSIVE_MS`) is not responding, and the child ends the command then.
5. **The command ends gracefully, and the log says so.** On Linux the command's tree is sent SIGTERM and given 10 s,
   then SIGKILL for what is left. On Windows a console command has no signal it must heed, and its job is ended at
   once. The child logs the parent's state, the silence, how many processes were ended by force and the command's exit,
   leaves its record at `orphaned`, and exits 124. The records are retained for whoever relaunches or resumes the job. A
   clean end removes them.

| run | Windows | Linux (WSL 2) |
|---|---|---|
| 2 threads for 1.5 s under a child, exit 5 | confirmed, exit 5, 3.000 s of processor time, peak 1.991 | confirmed, exit 5, 2.990 s, peak 1.950 |
| the parent killed 3 s into a 60 s burn | gone after 10.056 s with no keepalive; ended by force; records retained | gone after 10.056 s; SIGTERM, exit 143, none by force |
| the parent stopped (SIGSTOP), limits 1 s and 3 s | not run: Windows has no stop to send it | holds its record at 1.005 s; not responding at 3.017 s; SIGTERM, exit 143; the parent, let go, passed on 124 |

**From WSL** the Windows `tessera_run` holds the ticket in the one budget:
`tessera_run.exe --processors N -- wsl.exe -e bash /mnt/<path>/script.sh`. Windows does see the VM's processors: the
performance counter `\Process(vmmemwsl)\% Processor Time`, readable without elevation, climbed to 443% of one processor
during a two-processor burn. But the counter is the whole VM, and the VM is not in the job object, which contained only
`wsl.exe` (a peak of 0.061). Inside the VM each job's tree is readable from `/proc`, as `top` reads it. The Windows
`tessera_run` therefore puts the Linux one in front of the Linux command, after `-e`, `--exec` or `--`. The Linux `tessera_run`
is `$TESSERA_RUN_WSL` (a path inside WSL), else the `tessera_run` beside the Windows one, reached as
`/mnt/<drive>/...`. The Linux one pins the command to the host's mask inside the VM and makes it at least nice 10, then
reports its processors in its record, which the parent adds to its own reading. Without `-e` or `--`, or with no Linux
`tessera_run`, only `wsl.exe` is measured, and it says so.

| WSL run | result |
|---|---|
| two `yes` for 8 s, 2 processors | the command at affinity `fff`, nice 10; child 758 (Linux) confirmed as launched 46716 (the Windows `wsl.exe`); 16.080 s of processor time; peak 2.032 |
| the same for 60 s, the Windows parent killed at 6 s | the child found it gone after 10.135 s with no keepalive; SIGTERM, exit 143, none by force; `wsl.exe` ended about 12 s after the kill; no `yes` left in the VM; its record `orphaned 776 cpu 34640000 wall 16315524 exit 143` |
| the Linux suite, `wsl.exe -e bash tessera_linux.sh` | watched by child 661: exit 0, 27.120 s of processor time |

The child writes the wall time beside the processor time, and the parent takes the rate between two records on the
child's clock. A child's processor time never falls.

**Linux** (WSL 2, the whole suite carried to ext4): the host test ran 15 checks, 0 failed, with
the mask read from sysfs as `0xfff` and two threads peaking at 1.989 processors. The same run's job test ran 25
checks, 0 failed, on a device daemon of its own. A host daemon under WSL retains a budget apart from the Windows one: a
job in WSL shares the Windows budget only through the Windows `tessera_run`.

## Linux

Run on WSL 2: kernel 6.18, gcc 13.3, CUDA 13.3, on the RTX 3070. Carry the sources to ext4 by git: a tree object
from a scratch index, then `git archive`. The Linux build holds to these:

- `posix_tessera_measure.c` needs `_GNU_SOURCE` for `syscall` and `pid_t`.
- The timer thread runs while the daemon lives.
- gcc warns on `noinline` together with `inline`, and the error helpers use `ENGINE_NOINLINE_HELPER`.
- Platform-only strings sit behind their `#if`.
- The daemon uses its own string table, and each ticket names its signum.

**Under WSL each job reports its own bytes.** WSL reaches the device through the Windows driver, and its NVML lists
no process's memory, and dxcore's `D3DKMTQueryVideoMemoryInfo` answers only for the calling process (asked about
another it returns `0xC000000D`). So on a paravirtual kernel (`tessera_self_paravirtual`, from
`/proc/sys/kernel/osrelease`) the daemon's measure opens in **reported** mode and measures no pid. Each admitted
client starts a thread that reads its own process's device bytes through dxcore (`tessera_self_measure` in
`tessera_self.c`, `libdxcore.so` loaded at run time) and sends them every sweep as a `TESSERA_ASK_MEASURED` frame. It
sends one last reading before its release. The daemon applies each one exactly as it would a pid measurement:
growth, the peak retained, the wake. A daemon in reported mode ignores these frames from any job but the sender's own.

| test | Linux (WSL 2) |
|---|---|
| ledger | 0 failed |
| frame | 0 failed |
| measure | 9 cases, 0 failed: this process read 0 bytes, then 427,819,008 after allocating 256 MiB |
| job | 24 checks, 0 failed: declared 64 MiB, grew to and peaked at 427,819,008 |

gcc builds all of it with 0 warnings. On a native Linux driver the daemon measures each pid through NVML and
ignores reports. This machine has no native Linux NVIDIA driver, so that path has not run.

**One endpoint, one daemon.** A daemon that binds the endpoint itself, as one started by hand does, first connects to
it: if something answers, it says so and exits. It removes the socket file at idle only if that file is still the
one it bound.

## Service files

The system has one daemon. It gates the host's processors and every GPU that NVML lists, in one ledger of every job of
every user, and answers at one endpoint. Two daemons would each count a device as theirs, and race for it.

**`file tessera <job>` runs a job of the service,** and only when the reader names it. No build and no test runs
one (`includes/compute/tessera_service/tessera_service.c`, with a file of each system: `linux_tessera_service.c`,
`macos_tessera_service.c`, `windows_tessera_service.c` under `includes/platform`):

| job | what it does |
|---|---|
| `install` | builds the daemon in the tree (`build.sh`) with the reader's own rights, puts it and the service's files in place, and starts the service. It errs where the service is installed already |
| `start` | starts the service |
| `stop` | stops the service, gracefully, and waits until the daemon ends |
| `reinstall` | builds the daemon, stops the service as `stop` does, puts the daemon and the files in place again, and starts the service |
| `clean` | stops the service as `stop` does, then removes the service, the daemon, its user and its folder |

`install`, `reinstall` and `clean` act only once the daemon ends. Each stops the service first, and waits. Where the
program does not hold the system's rights, it runs itself again as `tessera-raised`. The system prompts the reader for the
rights: pkexec on Linux, the system's authorization on macOS, the system's prompt on Windows.
The raised program writes its account to a file in the reader's own folder, and the reader's program prints it. One that
holds the rights already, as one run with sudo does, runs the job itself and builds nothing. It installs the daemon
that the reader built.

**Linux, systemd system units** in `service/`. The install puts the daemon in `/usr/local/bin` and the units in
`/etc/systemd/system`, then enables and starts the socket.

- `tessera.socket` listens on `/run/tessera/tessera.sock`, the path every client looks for. systemd makes the folder
  as root, and every user may connect.
- On the first connection systemd starts `tessera.service`, which passes the socket over as fd 3 (`LISTEN_FDS=1`).
  The daemon takes that socket in place of one of its own (`platform_socket_handed`). When idle it exits and leaves
  the socket, and the next connection starts it again.
- **The daemon gets only what the unit names.** It runs as a user that systemd makes for it (`DynamicUser=yes`). That
  user has no login and no capability, and gains no privilege. Its own folder is `/var/lib/tessera` (`StateDirectory`), passed as
  `--state`, and the rest of the system is read-only to it. It has no network and cannot reach the home folders, and
  its temporary files are its own. It reads the devices that it measures and the processes that it reads, and touches nothing else.
- A stop waits for the daemon with no kill (`TimeoutStopSec=infinity`). `clean` removes the daemon's folder through
  `systemctl clean --what=state`, which acts only on a unit that stopped.
- A daemon that errors in place of a start (its history's seal fails, or the host's cores do not read) accepts and
  closes every connection that waits on the socket before it exits. The client errs, and systemd has nothing queued to
  start it for again. `StartLimitIntervalSec=0` keeps systemd's start limit from turning away the next real client.

On the Pi (Raspberry Pi OS, systemd) `file tessera install`, `start`, `stop`, `reinstall` and `clean` each ran with
root's rights. The installed socket admitted a job of `tessera_run`. The daemon ran as systemd's user with
`/var/lib/tessera`, and ended after its 5 s idle. The socket then started it again. `systemd-analyze verify` passes
both units.

**macOS, a launchd daemon:** `service/orior.tessera.plist`. The install makes the user `_tessera`, with the first id
from 200 to 400 that no user and no group holds. It makes `/private/var/tessera`, root's alone, for the socket, and
`/private/var/db/tessera`, open to `_tessera` alone, for the daemon. It puts the daemon in `/usr/local/bin` and the
plist in `/Library/LaunchDaemons`, then gives launchd the job (`launchctl bootstrap system`).

- launchd listens on the socket and starts the daemon as `_tessera` at the first connection. The daemon takes the
  socket from launchd (`launch_activate_socket`). When idle it exits, and the next connection starts it again.
- A stop is `launchctl bootout`. launchd sends SIGTERM, and `ExitTimeOut` 0 sets no limit on the wait. The job then
  waits until launchd holds the daemon no more.
- `clean` also removes `_tessera` and its group.

**Windows, a service of the service manager.** The install puts the daemon in `%ProgramFiles%\tessera` and makes
`%ProgramData%\tessera`, open to the system, the administrators and LocalService alone. It makes the service
`tessera`, which runs as LocalService from the start of the system: `tessera_daemon --service --idle never --state
<folder>`.

- The daemon makes its pipe with a DACL of its own. The system and the pipe's owner have every right. Every user that
  signed in reads and writes, but no other user creates an instance. A client opens it to read and to write data
  alone. `GENERIC_WRITE` holds the right to create an instance.
- A stop is the service manager's. The daemon tells the manager on each 2 s beat that it still stops, and the job
  waits until the manager reports it stopped.

CI compiles the jobs on macOS and on Windows. No CI job builds the daemon there, and no compiler has read its
launchd socket, or its service and pipe code for Windows. No Mac and no Windows machine ran them yet.

**Docker.** Mount the host's endpoint folder into the container at the same path:

```bash
docker run --gpus all -v /run/tessera:/run/tessera ...
```

The daemon reads a client's pid and user with `SO_PEERCRED`. The kernel gives them in the daemon's pid namespace, the
host's, and that is the pid NVML reports. A container in a user namespace of its own sees the socket's root as another
user, and its client's check of the daemon refuses it. `utils/test/includes/compute/tessera/tessera_socket_probe.c`
is a client with no device of its own. It submits one 1-byte job for a named device, and only a listening socket can
answer.

## Not built yet

- A native Linux run, measuring by pid through NVML, including a container's job. This machine has no native Linux
  NVIDIA driver.
- A container on WSL reports its own bytes only when dxcore is mounted into it (`--gpus`). The probe above had
  none.
- A job from WSL can't use the Windows daemon, which could measure it by the Windows pid.
