"""Run the locally signed app on synthetic inputs and check real process exit."""
from pathlib import Path
import subprocess
import sys
import tempfile


def sample_process(pid: int) -> None:
    # Only profile our test child. Print its call graph, omitting binary paths
    # and unrelated system metadata from the full diagnostic report.
    with tempfile.TemporaryDirectory() as work:
        report = Path(work) / "studio.txt"
        try:
            subprocess.run(
                ["/usr/bin/sample", str(pid), "1", "10", "-file", str(report)],
                check=True, timeout=15,
            )
            trace = report.read_text(errors="replace").partition("Call graph:")[2]
            trace = trace.partition("Binary Images:")[0].partition("Total number in stack")[0]
            print(trace[:50000], flush=True)
        except (OSError, subprocess.SubprocessError) as error:
            print(f"Sampling failed: {error}", flush=True)


def launch(executable: str, marker: str) -> None:
    args = [executable, "--self-test", marker]
    with subprocess.Popen(args) as child:
        try:
            try:
                status = child.wait(timeout=45)
            except subprocess.TimeoutExpired:
                print("Studio still running after 45 seconds. Sampling test process.", flush=True)
                sample_process(child.pid)
                status = child.wait(timeout=90)
            if status:
                raise subprocess.CalledProcessError(status, args)
        finally:
            if child.poll() is None:
                child.kill()


if __name__ == "__main__":
    for attempt in (1, 2):
        print(f"Studio launch {attempt}", flush=True)
        launch(sys.argv[1], sys.argv[2])
        print(f"PASS Studio process {attempt} exited normally", flush=True)
