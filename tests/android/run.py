"""Tests of the saves that the Android app gives to Ember (docs/ember-saves.md): no device and no window.

    python tests/android/run.py FOLDER              # the tests; FOLDER is for what the run makes, and is removed
    python tests/android/run.py FOLDER --broken     # also breaks the code in many ways; each has to fail a test
    python tests/android/run.py FOLDER --gradle     # also: Gradle refuses a test caller under the released id
    python tests/android/run.py FOLDER --real DIR   # also: every save in DIR (made by the game) counts as whole

It needs a JDK (JAVA_HOME, or javac on the path) and a C compiler (CC, else clang or gcc) for src/savestate.c, which
writes the sample states. fakes/ holds as much of Android and SDL as the code calls; that the calls are Android's own is
proven when the app is compiled."""
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
ANDROID = os.path.join(ROOT, "android")
MAIN = os.path.join(ANDROID, "app", "src", "main")
JAVA = os.path.join(MAIN, "java", "org", "belthasar", "ct")
SOURCES = ("SaveFiles.java", "SaveImport.java", "SaveLock.java", "SaveProvider.java", "GameActivity.java")

# File, what stands there, what takes its place. Each has to fail a test.
BROKEN = [
    ("SaveFiles.java", "sram.length != SRAM_BYTES", "false"),
    ("SaveFiles.java", "signature == 0xE41B && !sums", "false"),
    ("SaveFiles.java", "if (sums && (signature", "if ((signature"),
    ("SaveFiles.java", " || signature == (0xE400 | 2 * slot)", ""),
    ("SaveFiles.java", "return saves > 0;", "return true;"),
    ("SaveFiles.java", "final int sum = a + le16(sram, base + at) + carry;", "final int sum = a + le16(sram, base + at);"),
    ("SaveFiles.java", "le32(state, 0) != STATE_MAGIC || ", ""),
    ("SaveFiles.java", "le32(state, 4) != STATE_VERSION\n                || ", ""),
    ("SaveFiles.java", "\n                || le32(state, 8) != STATE_INFO", ""),
    ("SaveFiles.java", "state[info] == 0 || ", ""),
    ("SaveFiles.java", "(state[info + 2] & 255) > 128 || ", ""),
    ("SaveFiles.java", " || (state[info + 3] & 255) > 112", ""),
    ("SaveFiles.java", "if (length > PART_MAX)", "if (false)"),
    ("SaveFiles.java", "total != state.length || ", ""),
    ("SaveFiles.java", " || le32(state, lengths) != SRAM_BYTES", ""),
    ("SaveFiles.java", "return le16(record, 0x1FF8) == 0xE41B && ", "return "),
    ("SaveFiles.java", " && checksum(record, 0) == le16(record, 0x1FF0);", ";"),
    ("SaveFiles.java", "if (known.equals(id))", "if (id != null && id.contains(known))"),
    ("SaveFiles.java", " || Files.isSymbolicLink(folder.toPath())", ""),
    ("SaveFiles.java", "!attributes.isRegularFile()", "false"),
    ("SaveFiles.java", "size <= most && isWhole", "isWhole"),
    ("SaveFiles.java", "!now.equals(sha256) && !now.equals(expect)", "false"),
    ("SaveFiles.java", "!now.equals(sha256) && ", ""),
    ("SaveFiles.java", "Files.setLastModifiedTime(file, FileTime.fromMillis(modified));", ""),
    ("SaveFiles.java", "(isState(id) ? size > most : size != most)", "false"),
    ("SaveFiles.java", "taken.size() + got > most", "false"),
    ("SaveFiles.java", "bytes.length != size || ", ""),
    ("SaveFiles.java", " || !hex(sha256().digest(bytes)).equals(sha256)", ""),
    ("SaveFiles.java", "if (!isWhole(id, bytes))", "if (false)"),
    ("SaveFiles.java", 'text.contains("ENOSPC") || text.contains("No space left") || ', ""),
    ("SaveFiles.java", "if (isBusy())\n            throw", "if (false)\n            throw"),
    ("SaveFiles.java", "if (!lock.take())\n                    throw", "if (!lock.take() && false)\n                    throw"),
    ("SaveFiles.java", "System.nanoTime() - taken > SaveLock.MOST_WORK_MS * 1000000", "false"),
    ("SaveFiles.java", "                    settle(root);\n                    steps", "                    steps"),
    ("SaveFiles.java", "                    settle(root);\n                } finally", "                } finally"),
    ("SaveFiles.java", " && found.size() == SRAM_BYTES", ""),
    ("SaveFiles.java", 'delete(root.resolve("." + id + NEW));', ""),
    ("SaveFiles.java", "steps.force(file);", ""),
    ("SaveFiles.java", "steps.force(root);", ""),
    ("SaveFiles.java", "Files.move(from, to, StandardCopyOption.ATOMIC_MOVE);",
     'Files.deleteIfExists(to); steps.before("between"); Files.move(from, to);'),
    ("SaveImport.java", "        lock.hold();\n", ""),
    ("SaveImport.java", "            lock.release();\n", ""),
    ("SaveImport.java", "Os.fsync(out.getFD());", "if (false) Os.fsync(out.getFD());"),
    ("SaveImport.java", "Os.fsync(folder);", "if (false) Os.fsync(folder);"),
    ("SaveLock.java", "open().tryLock(0, 1, false);", "open().tryLock(0, 1, true);"),
    ("SaveLock.java", "if (System.nanoTime() > until)", "if (true)"),
    ("GameActivity.java", "        holdSaves();\n        super.onCreate(saved);", "        super.onCreate(saved);\n        holdSaves();"),
    ("GameActivity.java", "        holdSaves();\n", ""),
    ("SaveProvider.java", "saves.isRunning()", "false"),
    ("SaveProvider.java", "save.valid ? 1 : 0", "1"),
    ("SaveProvider.java", 'answer.putString("detail", note);', "{ }"),
    ("SaveFiles.java", "                    continue;\n                return new Content", "                    { }\n                return new Content"),
    ("SaveLock.java", "holders--;\n            throw e;", "throw e;"),
    ("SaveProvider.java", "Build.VERSION.SDK_INT < 28", "false"),
    ("SaveProvider.java", "!Arrays.asList(callers).contains(BuildConfig.SAVES_CALLER)\n                || ", "false || "),
    ("SaveProvider.java", "callers == null || ", ""),
    ("SaveProvider.java", "\n                || !packages.hasSigningCertificate(BuildConfig.SAVES_CALLER, certificate(), PackageManager.CERT_INPUT_SHA256)", ""),
    ("SaveProvider.java", '!"r".equals(mode)', "false"),
    ("SaveProvider.java", '!"/v1/files".equals(uri.getEncodedPath())', "false"),
    ("SaveProvider.java", 'SaveFiles.isState(save.id) ? "state" : "slot"', '"slot"'),
    ("SaveProvider.java", 'extras.getString("expect") == null || ', ""),
    ("SaveProvider.java", 'extras.containsKey("picture_size")', "false"),
    ("SaveProvider.java", 'if (answer.containsKey("ok"))', "if (false)"),
    ("SaveProvider.java", "Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState(folder))", "true"),
]
# The same for src/savestate.c, which samples.c checks: what stands there, what takes its place, and the one system
# ("nt" or "posix") that has the line.
BROKEN_C = [
    ("h[1] != VERSION || ", "", None),
    ("ok = ok && onDisk(f);", "", None),
    (" || errno == EINVAL", "", "posix"),
    (" || errno == ENOSYS", "", "posix"),
    ("(slot != CT_STATE_AUTO ? MOVEFILE_WRITE_THROUGH : 0)", "MOVEFILE_WRITE_THROUGH", "nt"),
    ("(slot != CT_STATE_AUTO ? MOVEFILE_WRITE_THROUGH : 0)", "0", "nt"),
    ("if (ok && slot != CT_STATE_AUTO) CtSaveFolderSync(to);", "if (ok) CtSaveFolderSync(to);", "posix"),
    ("if (ok && slot != CT_STATE_AUTO) CtSaveFolderSync(to);", "", "posix"),
]
# Every door asks who calls.
DOORS = ("query", "openFile", "call", "insert", "update", "delete")


def tool(name):
    home = os.environ.get("JAVA_HOME")
    return shutil.which(name, path=os.path.join(home, "bin") if home else None) or shutil.which(name)


def read(path):
    with open(path, encoding="utf-8") as file:
        return file.read().replace("\r\n", "\n")


def build_config():
    """The constants that Gradle gives the app, taken from its build file."""
    found = re.search(r"def savesCaller = \['([^']+)',\s*'([^']+)'\]", read(os.path.join(ANDROID, "app", "build.gradle")))
    if not found:
        sys.exit("FAILED  build.gradle names no caller")
    return ("package org.belthasar.ct;\n\nfinal class BuildConfig {\n"
            f'    static final String VERSION_NAME = "test", SAVES_CALLER = "{found[1]}", SAVES_CALLER_CERTIFICATE = "{found[2]}";\n}}\n')


def manifest():
    """The provider as the manifest declares it, and the setup screen's import of a battery."""
    text = read(os.path.join(MAIN, "AndroidManifest.xml"))
    provider = re.search(r"<provider\s.*?/>", text, re.S)
    wanted = ['android:name=".SaveProvider"', 'android:authorities="${applicationId}.saves"', 'android:process=":saves"',
              'android:exported="true"']
    missing = [w for w in wanted if not provider or w not in provider[0]]
    if not re.search(r"<queries>\s*<package android:name=\"\$\{savesCaller\}\" />", text):
        missing.append("queries")
    if "if (SRAM.equals(name)) SaveImport.place(" not in read(os.path.join(JAVA, "SetupActivity.java")):
        missing.append("SetupActivity's import under the lock")
    gradle_file = read(os.path.join(ANDROID, "app", "build.gradle"))
    if "def releasedId = 'dev.solivan.chronotriggerdefinitive'\n" not in gradle_file:
        missing.append("the edition's own application id")
    for item in missing:
        print("FAILED  manifest and setup:", item)
    return bool(missing)


def samples(folder, change=None):
    """The states, written by the game's own savestate.c, which samples.c also checks. Returns their folder, or None and
    what failed."""
    cc = os.environ.get("CC") or shutil.which("clang") or shutil.which("gcc") or sys.exit("no C compiler: set CC")
    out = os.path.join(folder, "samples") + os.sep
    code = os.path.join(folder, "c")
    for place in (out, code):
        shutil.rmtree(place, ignore_errors=True)
        os.makedirs(place)
    text = read(os.path.join(ROOT, "src", "savestate.c"))
    with open(os.path.join(code, "savestate.c"), "w", encoding="utf-8") as file:
        file.write(change(text) if change else text)
    program = os.path.join(folder, "samples.exe" if os.name == "nt" else "samples.out")
    built = subprocess.run([cc, "-O1", "-I", code, "-I", os.path.join(ROOT, "src"), os.path.join(HERE, "samples.c"),
                            "-o", program], capture_output=True, text=True)
    if built.returncode:
        sys.exit("samples.c does not compile:\n" + built.stderr)
    told = subprocess.run([program, out], capture_output=True, text=True)
    info = re.search(r"static final int STATE_INFO = (\d+);", read(os.path.join(JAVA, "SaveFiles.java")))[1]
    if told.returncode or f"info {info}" not in told.stdout:
        return None, "FAILED  the game's states: " + told.stdout.strip() + told.stderr
    return out, None


def run(folder, made, change=None):
    """Compiles and runs the tests. Returns the exit status and what they told."""
    work = os.path.join(folder, "work")
    shutil.rmtree(work, ignore_errors=True)
    code = os.path.join(work, "code")
    os.makedirs(code)
    for name in SOURCES:
        text = read(os.path.join(JAVA, name))
        if change and change[0] == name:
            text = change[1](text)
        with open(os.path.join(code, name), "w", encoding="utf-8") as file:
            file.write(text)
    with open(os.path.join(code, "BuildConfig.java"), "w", encoding="utf-8") as file:
        file.write(build_config())
    sources = [os.path.join(place, name) for top in (code, os.path.join(HERE, "fakes")) for place, _, names in os.walk(top)
               for name in names] + [os.path.join(HERE, "SaveTests.java")]
    classes = os.path.join(work, "classes")
    built = subprocess.run([tool("javac"), "-J-Xmx512m", "-nowarn", "-encoding", "UTF-8", "-d", classes, *sources],
                           capture_output=True, text=True)
    if built.returncode:
        sys.exit("the tests do not compile:\n" + built.stderr)
    try:
        told = subprocess.run([tool("java"), "-Xmx256m", "-cp", classes, "org.belthasar.ct.SaveTests", made,
                               os.path.join(work, "scratch")], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                              timeout=240)
    except subprocess.TimeoutExpired:
        return 1, "FAILED  the tests go on and on\n"
    return told.returncode, told.stdout


def broken(folder, made):
    changes = []
    for name, old, new in BROKEN:
        def change(text, name=name, old=old, new=new):
            if text.count(old) != 1:
                sys.exit(f"{name} has {text.count(old)} times: {old}")
            return text.replace(old, new)
        changes.append((name, f"{old.strip()} -> {new.strip()}", change))
    for door in DOORS:
        def open_door(text, door=door):
            opened = re.sub(rf"( {door}\([^{{]*\{{\n)        requireEmber\(\);\n", r"\1", text)
            if opened == text:
                sys.exit(f"{door} does not ask who calls")
            return opened
        changes.append(("SaveProvider.java", f"{door} asks nobody", open_door))
    missed = count = 0
    for old, new, only in BROKEN_C:
        if only not in (None, os.name):
            continue

        def change(text, old=old, new=new):
            if text.count(old) != 1:
                sys.exit(f"savestate.c has {text.count(old)} times: {old}")
            return text.replace(old, new)
        _, failed = samples(os.path.join(folder, "broken-c"), change)
        print(f"{'noticed' if failed else 'MISSED '} savestate.c: {old.strip()!r} -> {new.strip()!r}: {(failed or '')[8:150]}",
              flush=True)
        missed += failed is None
        count += 1
    for name, what, change in changes:
        status, told = run(folder, made, (name, change))
        failed = [line for line in told.splitlines() if line.startswith("FAILED")]
        print(f"{'noticed' if status else 'MISSED '} {name}: {what!r}: {failed[0][8:150] if failed else ''}", flush=True)
        missed += status == 0
    print(f"{len(changes) + count} changes, {missed} missed")
    return missed != 0


def gradle():
    """The released id takes no test caller, whatever is said about the test id."""
    caller = "-PctTestCaller=a.b=" + ":".join(["AB"] * 32)
    wrapper = os.path.join(ANDROID, "gradlew.bat" if os.name == "nt" else "gradlew")
    failed = False
    for ids in ([], ["-PctTestId="], ["-PctTestId=org.belthasar.ct"], ["-PctTestId= org.belthasar.ct "],
                ["-PctTestId=dev.solivan.chronotriggerdefinitive"]):
        told = subprocess.run([wrapper, "-q", "--offline", "help", caller, *ids], cwd=ANDROID, capture_output=True, text=True)
        refused = told.returncode != 0 and "ctTestCaller needs a ctTestId" in told.stderr
        print(f"{'refused' if refused else 'FAILED  accepted'} a test caller with {ids}")
        failed |= not refused
    return failed


def real(folder):
    """Saves the game itself wrote."""
    probe = os.path.join(folder, "Probe.java")
    with open(probe, "w", encoding="utf-8") as file:
        file.write("package org.belthasar.ct; public final class Probe { public static void main(String[] a) throws Exception {"
                   " boolean all = true; for (java.io.File f : new java.io.File(a[0]).listFiles()) {"
                   " if (!f.getName().matches(\"ct_sram\\\\.srm|ct_state(_auto|[1-5])\\\\.sav\")) continue;"
                   " boolean ok = SaveFiles.isWhole(f.getName(), java.nio.file.Files.readAllBytes(f.toPath()));"
                   " System.out.println(f.getName() + \" \" + f.length() + (ok ? \" whole\" : \" NOT whole\")); all &= ok; }"
                   " System.exit(all ? 0 : 1); } }\n")
    classes = os.path.join(folder, "probe")
    subprocess.run([tool("javac"), "-nowarn", "-d", classes, os.path.join(JAVA, "SaveFiles.java"),
                    os.path.join(JAVA, "SaveLock.java"), probe], check=True)
    return classes


def main():
    if not tool("javac") or not tool("java"):
        print("no JDK: skipped")
        return 77
    folder = os.path.abspath(sys.argv[1])
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    try:
        status = manifest()
        made, failed = samples(folder)
        if failed:
            print(failed)
            return 1
        ran, told = run(folder, made)
        print(told, end="")
        status |= ran != 0
        if "--real" in sys.argv:
            status |= subprocess.run([tool("java"), "-cp", real(folder), "org.belthasar.ct.Probe",
                                      sys.argv[sys.argv.index("--real") + 1]]).returncode != 0
        if "--gradle" in sys.argv:
            status |= gradle()
        if "--broken" in sys.argv:
            if ran:
                return 1
            status |= broken(folder, made)
        return int(status)
    finally:
        shutil.rmtree(folder, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
