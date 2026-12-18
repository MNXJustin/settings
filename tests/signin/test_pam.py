"""The PAM side: only SDDM and the lock screen ever try a PIN; anything odd
falls back to the password (pin-pam says "no")."""
import pathlib
import sys

DATA = pathlib.Path(__file__).resolve().parents[2] / "data" / "signin"
sys.path.insert(0, str(DATA))
import pin_pam  # noqa: E402

ENV = {"PAM_USER": "ana", "PAM_SERVICE": "sddm", "PAM_TYPE": "auth"}


def yes(req):
    yes.last = req
    return {"ok": True}


def test_the_pin_signs_in_at_sddm_and_the_lock_screen():
    assert pin_pam.decide(ENV, b"482916\x00", yes) == 0
    assert yes.last == {"op": "verify-pin", "user": "ana", "pin": "482916"}
    assert pin_pam.decide(dict(ENV, PAM_SERVICE="kde"), b"482916", yes) == 0


def test_sudo_polkit_su_ssh_never_take_a_pin():
    for svc in ("sudo", "polkit-1", "su", "sshd", "login", "", "kde-fingerprint"):
        assert pin_pam.decide(dict(ENV, PAM_SERVICE=svc), b"482916", yes) == 1


def test_passwords_never_reach_the_service():
    def boom(req):
        raise AssertionError("asked")
    for token in (b"correct horse", b"12ab", b"123", b"", b"1234567890123"):
        assert pin_pam.decide(ENV, token, boom) == 1


def test_any_failure_means_no_and_the_password_is_tried():
    def broken(req):
        raise OSError("no socket")
    assert pin_pam.decide(ENV, b"482916", broken) == 1
    assert pin_pam.decide(ENV, b"482916", lambda r: {"ok": "yes"}) == 1
    assert pin_pam.decide(ENV, b"482916", lambda r: None) == 1
    assert pin_pam.decide(dict(ENV, PAM_TYPE="account"), b"482916", yes) == 1


def test_the_pam_profile_filters_services_and_falls_through():
    text = (DATA / "pam-configs" / "raye-pin").read_text()
    assert "Auth-Type: Primary" in text
    for block in ("Auth:", "Auth-Initial:"):
        body = text.split(block, 1)[1]
        lines = [l.strip() for l in body.splitlines()[1:3]]
        assert lines[0].split() == ["[success=ignore", "default=1]", "pam_succeed_if.so", "quiet", "service", "in", "sddm:kde"]
        assert lines[1].startswith("[success=end default=ignore]")
        assert "pam_exec.so quiet expose_authtok /usr/libexec/raye-signin/pin-pam" in lines[1]
    prio = int(text.split("Priority:", 1)[1].split()[0])
    assert prio > 256  # before pam_unix, so pam_unix uses try_first_pass


def test_the_socket_is_per_connection_and_the_service_is_locked_down():
    socket_unit = (DATA / "units" / "raye-signind.socket").read_text()
    service = (DATA / "units" / "raye-signind@.service").read_text()
    assert "Accept=yes" in socket_unit and "SocketMode=0666" in socket_unit
    for want in ("StandardInput=socket", "ProtectHome=yes", "PrivateNetwork=yes", "StateDirectory=raye-signin",
                 "StateDirectoryMode=0700", "RuntimeMaxSec="):
        assert want in service
    # recovery runs chpasswd, which writes /etc/shadow
    assert "ProtectSystem=full" not in service and "ProtectSystem=strict" not in service


def test_the_service_starts_isolated_from_its_installed_folder(tmp_path):
    import shutil
    import subprocess
    for f in ("raye_signin.py", "raye_signind.py"):
        shutil.copy(DATA / f, tmp_path / f)
    r = subprocess.run(["python3", "-I", str(tmp_path / "raye_signind.py"), "--check"], cwd="/", capture_output=True)
    assert r.returncode == 0, r.stderr


def test_the_pam_helper_runs_as_a_program():
    import subprocess
    first = (DATA / "pin_pam.py").read_text().splitlines()[0]
    assert first == "#!/usr/bin/python3 -IS"  # one argument: the kernel does not split it
    r = subprocess.run([str(DATA / "pin_pam.py")], input=b"482916", capture_output=True,
                       env={"PAM_TYPE": "auth", "PAM_SERVICE": "sudo", "PAM_USER": "ana"})
    assert r.returncode == 1


def test_packaging_ships_and_removes_the_profile():
    root = DATA.parents[1]
    cmake = (root / "CMakeLists.txt").read_text()
    assert "pam-configs/raye-pin" in cmake and "RENAME pin-pam" in cmake and "raye-signind.socket" in cmake
    assert "raye-pin" in (root / "debian" / "raye-settings.prerm").read_text()
    control = (root / "debian" / "control").read_text()
    assert "libargon2-1" in control.split("Depends: libnotify-bin", 1)[1].split("\n")[0]
