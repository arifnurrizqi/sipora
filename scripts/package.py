Import("env")
from subprocess import check_call
from pathlib import Path

root = Path(env.subst("$PROJECT_DIR"))
def run(*args):
    check_call(["node", str(root / "scripts/sign.cjs"), *args], cwd=root)

run("prepare")
def package(source, target, env):
    run("sign", str(Path(target[0].get_abspath())))

env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", package)
