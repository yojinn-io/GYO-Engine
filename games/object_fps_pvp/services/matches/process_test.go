package matches

import (
	"bufio"
	"context"
	"io"
	"os"
	"os/exec"
	"strings"
	"testing"
	"time"
)

// The real Match executable as the service starts it (CTest
// object_fps_pvp.match_process, label network, sets GYO_PVP_MATCH and
// GYO_PVP_CONTENT; skipped otherwise).
func realMatch(t *testing.T) (string, string) {
	t.Helper()
	executable, content := os.Getenv("GYO_PVP_MATCH"), os.Getenv("GYO_PVP_CONTENT")
	if executable == "" {
		t.Skip("GYO_PVP_MATCH is not set")
	}
	return executable, content
}

// startWatched starts a Match of a room's map and team rule whose output the
// test reads line by line.
func startWatched(t *testing.T, idleSeconds, port int, mapID, teamRules string) (Running, <-chan string) {
	t.Helper()
	executable, content := realMatch(t)
	reader, writer := io.Pipe()
	local := &Local{Command: executable, Arguments: []string{"--content", content}, Advertise: "127.0.0.1",
		FirstPort: port, LastPort: port, IdleSeconds: idleSeconds, Output: writer}
	running, err := local.Start(context.Background(), Spec{MatchID: 5, Key: make([]byte, 32), Capacity: 2, Map: mapID, TeamRules: teamRules})
	if err != nil {
		t.Fatal(err)
	}
	lines := make(chan string, 64)
	go func() {
		scanner := bufio.NewScanner(reader)
		for scanner.Scan() {
			lines <- scanner.Text()
		}
		close(lines)
	}()
	go func() {
		<-running.Ended
		writer.Close()
	}()
	return running, lines
}

// waitFor reads lines until one contains text, or fails at the deadline.
func waitFor(t *testing.T, lines <-chan string, text string, within time.Duration) {
	t.Helper()
	deadline := time.After(within)
	for {
		select {
		case line, open := <-lines:
			if !open {
				t.Fatalf("the Match ended before saying %q", text)
			}
			t.Logf("match: %s", line)
			if strings.Contains(line, text) {
				return
			}
		case <-deadline:
			t.Fatalf("the Match did not say %q within %v", text, within)
		}
	}
}

// The Match says it plays once its UDP socket is open (the Product is built,
// the net Module's Configure opened it). The time it takes is logged: the
// connect target is handed out before it (declaration D6).
func TestTheRealMatchListensWithItsKey(t *testing.T) {
	started := time.Now()
	running, lines := startWatched(t, 60, 47811, "pvp_training_v1", "")
	defer func() {
		running.Stop()
		<-running.Ended
	}()
	waitFor(t, lines, "on UDP port 47811", 20*time.Second)
	t.Logf("the Match was listening %v after it was started", time.Since(started))
}

func TestTheRealMatchEndsWhenNobodyCame(t *testing.T) {
	running, lines := startWatched(t, 1, 47813, "pvp_training_v1", "")
	// Whatever the outcome, no Match is left holding the port.
	defer func() {
		running.Stop()
		<-running.Ended
	}()
	waitFor(t, lines, "no player for 1 s: the match ends", 20*time.Second)
	select {
	case <-running.Ended:
	case <-time.After(10 * time.Second):
		t.Fatal("the Match said it ends but its process went on")
	}
}

func TestTheRealMatchRefusesABadKey(t *testing.T) {
	executable, content := realMatch(t)
	command := exec.Command(executable, "--content", content, "--port", "47812", "--match-id", "5", "--admission-key-stdin")
	command.Stdin = strings.NewReader("not hex\n")
	output, err := command.CombinedOutput()
	exit, ok := err.(*exec.ExitError)
	if !ok || exit.ExitCode() != 2 || !strings.Contains(string(output), "not a hexadecimal key") {
		t.Fatalf("a bad key: %v\n%s", err, output)
	}
}

// The room's map is an expedition (safehouse research #414, E1): the Match
// plays its first leg, with the room's team rule, on the leg's arena.
func TestTheRealMatchPlaysTheExpeditionsFirstLeg(t *testing.T) {
	running, lines := startWatched(t, 60, 47814, "pvp_corners_v1", "survival")
	defer func() {
		running.Stop()
		<-running.Ended
	}()
	waitFor(t, lines, "the match plays pvp_corners_v1 (survival, stage field, the first leg of pvp_corners_v1)", 20*time.Second)
}

// The shipped safehouse expedition has a leg after its first (safehouse phase
// 2, E2): the Match starts on the first, on the safehouse stage. (Its move to
// the next leg is driven by players at the gate: tested in the world tests.)
func TestTheRealMatchStartsTheSafehouseExpedition(t *testing.T) {
	running, lines := startWatched(t, 60, 47816, "safehouse_team", "survival")
	defer func() {
		running.Stop()
		<-running.Ended
	}()
	waitFor(t, lines, "the match plays safehouse_team (survival, stage safehouse, the first leg of safehouse_team)", 20*time.Second)
}

// An expedition or a team rule the content does not have: the Match does not
// start. (Any team rule plays any expedition: there is no pair it refuses.)
func TestTheRealMatchRefusesAnExpeditionItCannotPlay(t *testing.T) {
	executable, content := realMatch(t)
	for _, c := range []struct {
		arguments []string
		says      string
	}{
		{[]string{"--expedition", "no_such_trip"}, "no installed expedition has the id 'no_such_trip'"},
		{[]string{"--expedition", "pvp_corners_v1", "--team-rules", "no_such_team_rules"}, "no installed team rule has the id 'no_such_team_rules'"},
	} {
		command := exec.Command(executable, append([]string{"--content", content, "--port", "47815"}, c.arguments...)...)
		output, err := command.CombinedOutput()
		exit, ok := err.(*exec.ExitError)
		if !ok || exit.ExitCode() != 2 || !strings.Contains(string(output), c.says) {
			t.Fatalf("[pvp-exp-match-refused] %v: %v\n%s", c.arguments, err, output)
		}
	}
}
