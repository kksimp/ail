#!/usr/bin/env python3
"""Tests for macshare: real processes, a fake Mac (MACSHARE_FAKE) and a fixed clock (MACSHARE_NOW).
Run: python3 tools/macshare/test_macshare.py"""
import json
import os
import signal
import subprocess
import sys
import tempfile
import time
import unittest

TOOL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "macshare.py")


class Case(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp(prefix="macshare-test-")
        self.t = 1_800_000_000
        self.mac = {"free_mb": 4000, "disk_gb": 50, "cores": 8, "load": 1.0, "discord": False}
        self.kids = []

    def tearDown(self):
        for k in self.kids:
            if k.poll() is None:
                k.kill()
            k.wait()
            k.stdout.close()
            k.stderr.close()

    def env(self, **more):
        path = os.path.join(self.d, "fake.json")
        with open(path + ".new", "w") as f:
            json.dump(self.mac, f)
        os.replace(path + ".new", path)
        e = {k: v for k, v in os.environ.items() if not k.startswith("MACSHARE")}
        return dict(e, MACSHARE_DIR=self.d, MACSHARE_FAKE=path, MACSHARE_NOW=str(self.t), MACSHARE_POLL="0.5", **more)

    def cli(self, *a, rc=0, **more):
        r = subprocess.run([sys.executable, TOOL, *a], env=self.env(**more), capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, rc, (a, r.stdout, r.stderr))
        return r.stdout.strip()

    def start(self, *a):
        k = subprocess.Popen([sys.executable, TOOL, *a], env=self.env(), stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        self.kids.append(k)
        return k

    def ask(self, project, *a):
        return self.cli("request", "--project", project, "--purpose", "test", *a)

    def tick(self, minutes=0):
        self.t += minutes * 60
        self.cli("tick")

    def state(self):
        with open(os.path.join(self.d, "state.json")) as f:
            return json.load(f)

    def running(self):
        return [b["id"] for b in self.state()["running"]]

    def until(self, what, seconds=20):
        end = time.time() + seconds
        while time.time() < end:
            try:
                if what():
                    return
            except (OSError, ValueError):
                pass
            time.sleep(0.1)
        self.fail("timed out")

    def test_jobs_that_fit_share_and_the_rest_wait(self):
        a = self.ask("ail", "--cpu", "4", "--mem", "2000")
        b = self.ask("allium", "--cpu", "4", "--mem", "2000")
        c = self.ask("lyric-studio", "--cpu", "1", "--mem", "100")
        self.assertEqual(self.running(), [a, b])
        self.assertIn("cores: 8 of 8", self.cli("status", c))
        self.cli("release", a)
        self.assertEqual(self.running(), [b, c])

    def test_memory_adds_up_and_a_job_over_the_cap_runs_alone(self):
        a = self.ask("ail", "--cpu", "1", "--mem", "4000")
        b = self.ask("ail-llm", "--cpu", "1", "--mem", "6000")
        self.assertIn("memory: 4000 of 5120", self.cli("status", b))
        self.cli("release", a)
        self.assertEqual(self.running(), [b])

    def test_one_gpu_job_at_a_time(self):
        a = self.ask("ail-llm", "--gpu", "--cpu", "1", "--mem", "500")
        b = self.ask("lyric-studio", "--gpu", "--cpu", "1", "--mem", "500")
        c = self.ask("ail", "--cpu", "1", "--mem", "500")
        self.assertEqual(self.running(), [a, c])
        self.assertIn("GPU is booked", self.cli("status", b))

    def test_a_quiet_job_runs_alone(self):
        a = self.ask("ail", "--cpu", "1", "--mem", "100")
        q = self.ask("lyric-studio", "--quiet")
        self.assertIn("quiet", self.cli("status", q))
        self.cli("release", a)
        b = self.ask("ail", "--cpu", "1", "--mem", "100")
        self.assertEqual(self.running(), [q])
        self.cli("release", q)
        self.assertEqual(self.running(), [b])

    def test_small_jobs_pass_only_for_a_while(self):
        a = self.ask("ail", "--cpu", "6")
        big = self.ask("ail-llm", "--cpu", "8")
        s1 = self.ask("allium", "--cpu", "1", "--mem", "100")
        self.assertEqual(self.running(), [a, s1])
        self.t += 31 * 60
        s2 = self.ask("allium", "--cpu", "1", "--mem", "100")
        self.assertNotIn(s2, self.running())
        self.assertIn(big, self.cli("status", s2))

    def test_ail_and_kaleb_decide_the_order(self):
        a = self.ask("ail", "--cpu", "8")
        b = self.ask("allium", "--cpu", "8")
        c = self.ask("lyric-studio", "--cpu", "8")
        self.cli("first", c, "--project", "allium", rc=2)
        self.cli("force", c, "--project", "allium", rc=2)
        self.cli("first", c, "--project", "ail")
        self.assertEqual(self.running(), [a])  # it never pushes a running job out
        self.cli("release", a)
        self.assertEqual(self.running(), [c])
        self.cli("force", b, "--project", "ail")
        self.assertEqual(self.running(), [c, b])

    def test_a_decision_sent_past_the_command_line_is_refused_too(self):
        self.ask("ail", "--cpu", "1")
        with open(os.path.join(self.d, "inbox", "1-hold.json"), "w") as f:
            json.dump({"op": "hold", "project": "allium", "minutes": 60}, f)
        self.tick()
        self.assertIsNone(self.state()["hold"])

    def test_hold_starts_nothing_and_ends_by_itself(self):
        a = self.ask("ail", "--cpu", "1")
        self.cli("hold", "240", "music timings", "--project", "kaleb")
        b = self.ask("allium", "--cpu", "1", "--mem", "10")
        k = self.ask("Kaleb", "--cpu", "1", "--mem", "10")
        self.assertEqual(self.running(), [a, k])
        self.assertIn("music timings", self.cli("status", b))
        self.tick(241)
        self.assertIn(b, self.running())

    def test_heavy_jobs_wait_for_discord_and_unbooked_model_runs(self):
        self.mac["discord"] = True
        h = self.ask("ail", "--cpu", "4")
        light = self.ask("ail", "--cpu", "1", "--mem", "200")
        self.assertEqual(self.running(), [light])
        self.assertIn("Discord", self.cli("status", h))
        self.mac.update(discord=False, procs={"999999": [1, 90.0, "x", "python3 -m mlx_lm.generate"]})
        self.tick()
        self.assertIn("999999", self.cli("status", h))
        self.mac["procs"] = {"999999": [1, 99.0, "x", "python3 macshare.py inbox --project ail-llm"]}
        self.tick()
        self.assertIn(h, self.running())  # the name alone is not a model run
        self.cli("release", h)
        self.mac["procs"] = {"999999": [1, 99.0, "x", "/w/music-flux/Ail-LLM/seed build /w/Ail-LLM/src/main.ail"]}
        h = self.ask("ail", "--cpu", "4")
        self.assertIn(h, self.running())  # nor is a build in a folder with that name
        self.cli("release", h)
        self.mac["procs"] = {"999999": [1, 90.0, "x", "/w/Ail-LLM/build/ail-llm run m"]}
        h = self.ask("ail", "--cpu", "4")
        self.assertNotIn(h, self.running())
        self.mac["procs"] = {"999999": [1, 2.0, "x", "python3 -m mlx_lm.server"]}  # idle
        self.tick()
        self.assertIn(h, self.running())

    def test_a_booked_model_run_is_not_an_unbooked_one(self):
        self.start("run", "--project", "ail-llm", "--purpose", "t", "--cpu", "1", "--mem", "100", "--", "sleep", "60")
        self.until(lambda: len(self.state()["running"][0]["pids"]) == 2)
        child = max(int(p) for p in self.state()["running"][0]["pids"])
        self.mac["procs"] = {"999999": [child, 90.0, "x", "llama-bench"]}
        b = self.ask("ail", "--cpu", "4")
        self.assertIn(b, self.running())

    def test_low_memory_and_disk_hold_starts(self):
        self.mac["free_mb"] = 900
        b = self.ask("ail", "--mem", "3000")
        self.assertIn("memory is low", self.cli("status", b))
        self.mac.update(free_mb=4000, disk_gb=5)
        self.tick()
        self.assertIn("disk is low", self.cli("status", b))
        light = self.ask("ail", "--cpu", "1", "--mem", "100")
        self.assertEqual(self.running(), [light])

    def test_run_passes_the_exit_code_and_frees_the_booking(self):
        self.cli("run", "--project", "ail", "--purpose", "t", "--", "sh", "-c", "exit 7", rc=7)
        s = self.state()
        self.assertEqual((s["running"], s["recent"][-1]["why"]), ([], "finished, exit code 7"))
        self.cli("run", "--project", "ail", "--purpose", "t", "--", "/no/such/program", rc=127)
        self.assertEqual(self.running(), [])

    def test_run_inside_a_booked_job_does_not_book_again(self):
        inner = "%s %s run --project ail --purpose inner -- echo inside" % (sys.executable, TOOL)
        self.assertEqual(self.cli("run", "--project", "ail", "--purpose", "outer", "--quiet", "--", "sh", "-c", inner), "inside")
        self.assertEqual(len(self.state()["recent"]), 1)

    def test_a_killed_wrapper_keeps_the_booking_until_the_job_ends(self):
        k = self.start("run", "--project", "ail", "--purpose", "t", "--", "sleep", "60")
        self.until(lambda: len(self.state()["running"][0]["pids"]) == 2)
        child = [int(p) for p in self.state()["running"][0]["pids"] if int(p) != k.pid][0]
        k.kill()
        k.wait()
        self.tick()
        self.assertEqual(len(self.running()), 1)
        os.kill(child, signal.SIGKILL)
        self.until(lambda: (self.tick(), self.running() == [])[1])
        self.assertEqual(self.state()["recent"][-1]["why"], "its process is gone")

    def test_a_killed_waiter_leaves_the_queue(self):
        self.ask("ail", "--quiet")
        k = self.start("run", "--project", "allium", "--purpose", "t", "--", "true")
        self.until(lambda: self.state()["queue"])
        k.kill()
        k.wait()
        self.tick()
        self.assertEqual(self.state()["queue"], [])

    def test_a_stopped_waiter_withdraws(self):
        self.ask("ail", "--quiet")
        k = self.start("run", "--project", "allium", "--purpose", "t", "--", "true")
        self.until(lambda: self.state()["queue"])
        k.terminate()
        self.assertEqual(k.wait(20), 143)
        self.assertEqual(self.state()["queue"], [])

    def test_a_reused_pid_is_not_the_old_job(self):
        self.start("run", "--project", "ail", "--purpose", "t", "--", "sleep", "60")
        self.until(lambda: len(self.state()["running"][0]["pids"]) == 2)
        s = self.state()
        s["running"][0]["pids"] = {p: "Mon Jan 1 00:00:00 2001" for p in s["running"][0]["pids"]}
        with open(os.path.join(self.d, "state.json"), "w") as f:
            json.dump(s, f)
        self.tick()
        self.assertEqual(self.running(), [])

    def test_a_late_job_keeps_its_booking_and_its_project_is_told_once(self):
        self.start("run", "--project", "ail", "--purpose", "t", "--minutes", "5", "--quiet", "--", "sleep", "60")
        self.until(lambda: len(self.state()["running"][0]["pids"]) == 2)
        self.ask("allium")
        self.tick(6)
        self.tick(1)
        self.assertEqual(len(self.running()), 1)
        self.assertEqual(self.cli("inbox", "--project", "ail").count("over its time"), 1)

    def test_a_booking_with_no_process_ends_on_time(self):
        a = self.ask("ail", "--minutes", "30")
        self.tick(29)
        self.assertEqual(self.running(), [a])
        self.cli("extend", a, "60")
        self.tick(40)
        self.assertEqual(self.running(), [a])
        self.ask("allium", "--quiet")
        self.assertIn("extend refused", self.cli("extend", a, "60"))
        self.tick(30)
        self.assertNotIn(a, self.running())

    def test_messages_reach_the_other_project_and_asks_stay_open(self):
        self.cli("tell", "all", "seed is out", "--project", "ail")
        q = self.cli("ask", "Lyric Studio", "is mm32_pack stable?", "--project", "ail")
        self.assertIn("nothing new", self.cli("inbox", "--project", "ail"))
        first = self.cli("inbox", "--project", "lyric-studio")
        self.assertIn("seed is out", first)
        again = self.cli("inbox", "--project", "lyric-studio")
        self.assertNotIn("seed is out", again)
        self.assertIn("mm32_pack", again)
        self.assertIn("seed is out", self.cli("inbox", "--project", "allium"))
        self.assertNotIn("mm32_pack", self.cli("inbox", "--project", "allium"))
        self.cli("answer", q, "yes", "--project", "lyric-studio")
        self.assertIn("yes", self.cli("inbox", "--project", "ail"))
        self.assertIn("nothing new", self.cli("inbox", "--project", "lyric-studio"))
        self.assertNotIn("open ask", self.cli("board"))

    def test_a_waiting_session_gets_the_message_at_once(self):
        old = self.cli("ask", "allium", "older ask", "--project", "ail")
        self.cli("inbox", "--project", "allium")
        k = self.start("inbox", "--project", "allium", "--wait", "1")
        time.sleep(1)
        self.assertIsNone(k.poll())  # the old, already read ask does not end the wait
        self.cli("tell", "allium", "pin is ready", "--project", "ail")
        text = k.communicate(timeout=15)[0]
        self.assertIn("pin is ready", text)
        self.assertIn(old, text)
        self.assertIn("read by allium", self.cli("inbox", "--project", "ail", "--all"))

    def test_a_booking_outlives_the_commands_run_under_it(self):
        a = self.ask("ail")
        self.cli("run", "--booking", a, "--", "true")
        self.tick(30)
        self.cli("run", "--booking", a, "--", "true")
        self.assertEqual(self.running(), [a])
        self.cli("release", a)
        self.assertEqual(self.running(), [])

    def test_a_folder_tool_session_only_drops_files(self):
        bid = self.cli("request", "--project", "ail", "--purpose", "t", MACSHARE_REMOTE="1")
        self.assertFalse(os.path.exists(os.path.join(self.d, "state.json")))
        self.tick()
        self.assertEqual(self.running(), [bid])
        self.assertIn("running", self.cli("status", bid, MACSHARE_REMOTE="1"))

    def test_bad_input_does_not_stop_the_broker(self):
        os.makedirs(os.path.join(self.d, "inbox"))
        for i, text in enumerate(("{not json", "[]", '{"op": "request"}', '{"id": 1}')):
            with open(os.path.join(self.d, "inbox", "%d.json" % i), "w") as f:
                f.write(text)
        a = self.ask("ail")
        self.assertEqual(self.running(), [a])

    def test_twenty_at_once(self):
        kids = [self.start("run", "--project", "p%d" % i, "--purpose", "t", "--quiet", "--", "sh", "-c",
                           "mkdir %s/alone && sleep 0.05 && rmdir %s/alone" % (self.d, self.d)) for i in range(20)]
        self.assertEqual([k.wait(180) for k in kids], [0] * 20)  # mkdir fails if two ever overlap
        self.assertEqual(self.running(), [])


if __name__ == "__main__":
    unittest.main()
