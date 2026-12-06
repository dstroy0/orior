# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py services: the servers that the CLI's suites sign in to, as containers of the machine's own Docker.

    up [NAME...]    start the services, and wait for each.
    status          show each service.
    down            remove the services and their secrets.

The services are PostgreSQL 16, MySQL 8.4, MariaDB 11, an ssh hop beside PostgreSQL, and CUPS. test_db_servers,
test_pg, test_mysql, test_ipp and test_ipp_jobs run their live cases on them. A suite ignores those cases where no
service answers. Each service listens on 127.0.0.1 alone, at a port of its own past the usual ones. Thus no service
meets a database or a printer of the machine's own.

CUPS has one shared printer, `orior`, whose device is a port where nothing listens. Thus it takes every job and
prints none, and a job stays queued until a case cancels it. The suites reach it from Docker's network, which CUPS
counts as another host. That host must sign in to prove that it owns a job, and so the service lets it cancel a job
with no sign-in. CUPS on the reader's own machine trusts the owner's name the same way.

The first `up` makes the services' passwords and the hop's key, and keeps them under build/services, which only the
user reads. No command prints them. `harness.py cli test` reads them from there for each service that runs, and
gives each suite the ORIOR_* settings that name it. A setting that the caller gives already wins.

PostgreSQL asks orior_md5 for an md5 password and orior_plain for a cleartext one, as test_pg.c checks, and SCRAM of
every other user. Its port inside its container is its port outside it. The tunnel's check reaches it through the hop
at the port that ORIOR_PG_ADDRESS names. MySQL allows mysql_native_password, which test_mysql.c signs in with."""

import json
import os
import shutil
import stat
import subprocess
import sys
import time
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402
from utils.tools import toolchain_where  # noqa: E402

SERVICES_BUILD = findroot.at("build", "services")
STATE = os.path.join(SERVICES_BUILD, "state.json")
NETWORK = "orior-svc"
READY_SECONDS = 180
SSH_USER = "tester"

# Each service: its container, its image, its port on 127.0.0.1 and inside the container, and its readiness check
SERVICES = {
    "pg": {"container": "orior-svc-pg", "image": "postgres:16", "port": 15432, "inner": 15432},
    "mysql": {"container": "orior-svc-mysql", "image": "mysql:8.4", "port": 13306, "inner": 3306},
    "mariadb": {"container": "orior-svc-mariadb", "image": "mariadb:11", "port": 13307, "inner": 3306},
    "ssh": {"container": "orior-svc-ssh", "image": "lscr.io/linuxserver/openssh-server:latest", "port": 12222, "inner": 2222},
    "cups": {"container": "orior-svc-cups", "image": "olbat/cupsd:latest", "port": 13631, "inner": 631},
}

# The CUPS service's printer: added and shared, then its cancel let go with no sign-in, and the scheduler told to
# read its settings again
CUPS_PRINTER = "orior"
CUPS_SETUP = ("lpadmin -p " + CUPS_PRINTER + " -E -v socket://127.0.0.1:9 && lpadmin -p " + CUPS_PRINTER
              + " -o printer-is-shared=true && cupsctl --share-printers && sed -i "
              + "'/<Limit Cancel-Job CUPS-Authenticate-Job>/,/<\\/Limit>/{/Require user/d}' /etc/cups/cupsd.conf"
              + " && kill -HUP 1")

PG_HBA = "local all all trust\nhost all orior_md5 all md5\nhost all orior_plain all password\nhost all all all scram-sha-256\n"


# Docker as this tree's imp finds it, looked up once for the run: a list of the one answer, None where it finds none
DOCKER = []


def docker_program(quiet=True):
    """The path of Docker, as this tree's imp finds it, else None. Without `quiet`, a miss says how to give its folder."""
    if not DOCKER or (DOCKER[0] is None and not quiet):
        DOCKER[:] = [toolchain_where.where("docker", quiet=quiet)]
    return DOCKER[0]


def docker(words, **kw):
    return subprocess.run([docker_program() or "docker", *words], stdin=subprocess.DEVNULL, **kw)


def docker_answers():
    """1 where the machine's Docker answers, else the reason it does not printed and 0."""
    if docker_program(quiet=False) is None:
        print("services: no docker on this machine. Install Docker Engine (Linux) or Docker Desktop, then run this again.")
        return 0
    ran = docker(["info", "--format", "{{.OSType}}"], capture_output=True, text=True, errors="replace")
    if ran.returncode != 0:
        print("services: docker does not answer: %s" % (ran.stderr.strip().splitlines() or ["no reason given"])[-1])
        print("  Start the engine, and on Linux add the user to the docker group (sudo usermod -aG docker $USER), then log in again.")
        return 0
    if ran.stdout.strip() != "linux":
        print("services: Docker's engine runs %s containers; the services are Linux images. Switch it with "
              "harness.py container engine linux." % ran.stdout.strip())
        return 0
    return 1


def private(path):
    """`path` made readable and writable by the user alone."""
    os.chmod(path, stat.S_IRUSR | stat.S_IWUSR)


def secret():
    """A password of 24 characters from the system's random source, letters and digits alone."""
    alphabet = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
    return "".join(alphabet[byte % len(alphabet)] for byte in os.urandom(24))


def state_read():
    """The services' secrets, made and kept at the first call: their passwords and the path of the hop's key."""
    os.makedirs(SERVICES_BUILD, exist_ok=True)
    os.chmod(SERVICES_BUILD, stat.S_IRWXU)
    if os.path.isfile(STATE):
        with open(STATE, encoding="utf-8") as retained:
            return json.load(retained)
    key = os.path.join(SERVICES_BUILD, "ssh_id")
    if os.path.exists(key):
        os.remove(key)
    if os.path.exists(key + ".pub"):
        os.remove(key + ".pub")
    subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", key, "-C", "orior-services"], check=True)
    private(key)
    state = {"pg": secret(), "mysql": secret(), "mariadb": secret(), "key": key}
    with open(STATE, "w", encoding="utf-8") as retained:
        json.dump(state, retained)
    private(STATE)
    return state


def container_state(name):
    """The state of the container `name`: running, exited and the rest, or none where there is no such container."""
    ran = docker(["container", "inspect", "--format", "{{.State.Status}}", name], capture_output=True, text=True)
    return ran.stdout.strip() if ran.returncode == 0 else "none"


def ssh_words(state):
    """The ssh command that signs in to the hop with its key, and records no host key of it."""
    return ["ssh", "-i", state["key"], "-p", str(SERVICES["ssh"]["port"]), "-o", "StrictHostKeyChecking=no",
            "-o", "UserKnownHostsFile=" + os.devnull, "-o", "LogLevel=ERROR"]


def run_words(name, state):
    """The docker run words that start the service `name`."""
    service = SERVICES[name]
    words = ["run", "-d", "--name", service["container"], "--network", NETWORK,
             "-p", "127.0.0.1:%d:%d" % (service["port"], service["inner"])]
    if name == "pg":
        hba = os.path.join(SERVICES_BUILD, "pg_hba.conf")
        with open(hba, "w", encoding="utf-8") as written:
            written.write(PG_HBA)
        return words + ["-e", "POSTGRES_PASSWORD=" + state["pg"], "-v", hba + ":/etc/orior_hba.conf:ro",
                        service["image"], "-c", "hba_file=/etc/orior_hba.conf", "-c", "port=%d" % service["inner"]]
    if name == "mysql":
        return words + ["-e", "MYSQL_ROOT_PASSWORD=" + state["mysql"], service["image"], "--mysql-native-password=ON"]
    if name == "mariadb":
        return words + ["-e", "MARIADB_ROOT_PASSWORD=" + state["mariadb"], service["image"]]
    if name == "cups":
        return words + [service["image"]]
    with open(state["key"] + ".pub", encoding="utf-8") as public:
        key = public.read().strip()
    return words + ["-e", "USER_NAME=" + SSH_USER, "-e", "PUBLIC_KEY=" + key,
                    "-e", "DOCKER_MODS=linuxserver/mods:openssh-server-ssh-tunnel", service["image"]]


def answers(name, state):
    """1 where the service `name` answers as the suites ask it."""
    container = SERVICES[name]["container"]
    if name == "pg":
        words = ["exec", container, "pg_isready", "-U", "postgres", "-h", "127.0.0.1", "-p", str(SERVICES["pg"]["inner"])]
    elif name == "mysql":
        words = ["exec", container, "mysql", "-uroot", "-p" + state["mysql"], "-h", "127.0.0.1", "-e", "SELECT 1"]
    elif name == "mariadb":
        words = ["exec", container, "mariadb", "-uroot", "-p" + state["mariadb"], "-h", "127.0.0.1", "-e", "SELECT 1"]
    elif name == "cups":
        return cups_lists_printer()
    else:
        ran = subprocess.run([*ssh_words(state), "-o", "BatchMode=yes", "-o", "ConnectTimeout=5",
                              SSH_USER + "@127.0.0.1", "true"], stdin=subprocess.DEVNULL, capture_output=True, check=False)
        return ran.returncode == 0
    return docker(words, capture_output=True).returncode == 0


def cups_lists_printer():
    """1 where the CUPS service, asked from this machine, lists its shared printer. That is after the scheduler read
    its settings again."""
    address = "http://127.0.0.1:%d/printers/%s" % (SERVICES["cups"]["port"], CUPS_PRINTER)
    try:
        with urllib.request.urlopen(address, timeout=5) as page:
            return (page.status == 200) and (CUPS_PRINTER.encode() in page.read())
    except (OSError, ValueError):
        return False


def cups_configured():
    """The CUPS service's printer added, once its scheduler answers inside its container: 1, or 0 with why printed."""
    container = SERVICES["cups"]["container"]
    until = time.monotonic() + READY_SECONDS
    while docker(["exec", container, "lpstat", "-r"], capture_output=True).returncode != 0:
        if time.monotonic() >= until:
            print("  cups: its scheduler did not start within %d seconds; docker logs %s shows why" % (READY_SECONDS, container))
            return 0
        time.sleep(1)
    made = docker(["exec", container, "sh", "-c", CUPS_SETUP], capture_output=True, text=True, errors="replace")
    if made.returncode != 0:
        print("  cups: its printer was not added:")
        for line in made.stderr.strip().splitlines() or ["no reason given"]:
            print("    " + line)
        return 0
    return 1


def started(name, state):
    """The service `name` started where it does not run, and waited on until it answers: 1, or 0 with why printed."""
    container = SERVICES[name]["container"]
    now = container_state(container)
    if now != "running":
        if now != "none":
            docker(["rm", "-f", container], capture_output=True)
        made = docker(run_words(name, state), capture_output=True, text=True, errors="replace")
        if made.returncode != 0:
            # each line of docker's answer: its last line is often its own hint to read --help, and the reason is above
            print("  %s: did not start:" % name)
            for line in made.stderr.strip().splitlines() or ["no reason given"]:
                print("    " + line)
            return 0
        if (name == "cups") and not cups_configured():
            return 0
    until = time.monotonic() + READY_SECONDS
    while time.monotonic() < until:
        if answers(name, state):
            print("  %s: answers at 127.0.0.1:%d" % (name, SERVICES[name]["port"]), flush=True)
            return 1
        time.sleep(1)
    print("  %s: did not answer within %d seconds; docker logs %s shows why" % (name, READY_SECONDS, container))
    return 0


def cmd_services_up(a):
    if not docker_answers():
        return 1
    names = a.names or list(SERVICES)
    unknown = [name for name in names if name not in SERVICES]
    if unknown:
        print("services: no service named %s; the services are %s" % (", ".join(unknown), ", ".join(SERVICES)))
        return 1
    # the hop reaches PostgreSQL on their network, and so PostgreSQL starts with it
    if "ssh" in names and "pg" not in names:
        names = ["pg", *names]
    state = state_read()
    if docker(["network", "inspect", NETWORK], capture_output=True).returncode != 0:
        docker(["network", "create", NETWORK], capture_output=True, check=False)
    failing = [name for name in names if not started(name, state)]
    print("services: %d up, %d not%s" % (len(names) - len(failing), len(failing),
                                        (": " + ", ".join(failing)) if failing else ""), flush=True)
    return 1 if failing else 0


def cmd_services_status(a):
    del a
    if not docker_answers():
        return 1
    for name, service in SERVICES.items():
        print("  %-8s %-10s 127.0.0.1:%d  %s" % (name, container_state(service["container"]), service["port"], service["image"]))
    return 0


def cmd_services_down(a):
    del a
    if not docker_answers():
        return 1
    for service in SERVICES.values():
        docker(["rm", "-f", service["container"]], capture_output=True)
    docker(["network", "rm", NETWORK], capture_output=True)
    shutil.rmtree(SERVICES_BUILD, ignore_errors=True)
    print("services: down, their secrets taken away")
    return 0


def settings():
    """The ORIOR_* settings that name each service that runs, for a suite's environment: none where no service runs or
    where this machine has no Docker. The suites ignore the cases of a service that has none."""
    if not os.path.isfile(STATE) or docker_program() is None:
        return {}
    with open(STATE, encoding="utf-8") as retained:
        state = json.load(retained)
    named = {}
    if container_state(SERVICES["pg"]["container"]) == "running":
        named["ORIOR_PG_ADDRESS"] = "127.0.0.1:%d" % SERVICES["pg"]["port"]
        named["ORIOR_PG_PASSWORD"] = state["pg"]
        if container_state(SERVICES["ssh"]["container"]) == "running":
            named["ORIOR_TEST_SSH"] = " ".join(ssh_words(state))
            named["ORIOR_TEST_SSH_HOST"] = SSH_USER + "@127.0.0.1"
            named["ORIOR_TEST_SSH_TO"] = SERVICES["pg"]["container"]
    if container_state(SERVICES["mysql"]["container"]) == "running":
        named["ORIOR_MYSQL_ADDRESS"] = "127.0.0.1:%d" % SERVICES["mysql"]["port"]
        named["ORIOR_MYSQL_PASSWORD"] = state["mysql"]
    if container_state(SERVICES["mariadb"]["container"]) == "running":
        named["ORIOR_MARIADB_ADDRESS"] = "127.0.0.1:%d" % SERVICES["mariadb"]["port"]
        named["ORIOR_MARIADB_PASSWORD"] = state["mariadb"]
    if container_state(SERVICES["cups"]["container"]) == "running":
        named["ORIOR_CUPS"] = "127.0.0.1:%d" % SERVICES["cups"]["port"]
    return named


def register(sub):
    """The services group's commands added to harness.py's subparsers."""
    group = sub.add_parser("services", help="the servers that the CLI's suites sign in to, as containers of this machine's Docker")
    services = group.add_subparsers(dest="command", required=True)
    p = services.add_parser("up", help="each service started, or those named, and waited on until it answers")
    p.add_argument("names", nargs="*", help="pg, mysql, mariadb, ssh or cups; every one where none is named")
    p.set_defaults(fn=cmd_services_up)
    p = services.add_parser("status", help="each service and its state")
    p.set_defaults(fn=cmd_services_status)
    p = services.add_parser("down", help="each service, its network and its secrets taken away")
    p.set_defaults(fn=cmd_services_down)
