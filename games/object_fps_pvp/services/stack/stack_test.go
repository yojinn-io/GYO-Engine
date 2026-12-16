package stack

import (
	"bytes"
	"context"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"strconv"
	"sync"
	"testing"
	"time"

	"gyo.local/object_fps_pvp/services/internal/api"
	"gyo.local/object_fps_pvp/services/matches"
	"gyo.local/object_fps_pvp/services/token"
)

// fakeProvider starts no process: it remembers each Match's key, so the test
// verifies the tokens as that Match would.
type fakeProvider struct {
	mu     sync.Mutex
	keys   map[uint64][]byte
	specs  []matches.Spec
	refuse bool
	ended  chan struct{}
	// hold, when set, keeps each Start until it is closed: a Match slow to
	// come up.
	hold chan struct{}
}

func newFakeProvider() *fakeProvider {
	return &fakeProvider{keys: map[uint64][]byte{}, ended: make(chan struct{})}
}

func (p *fakeProvider) Start(_ context.Context, spec matches.Spec) (matches.Running, error) {
	p.mu.Lock()
	hold := p.hold
	p.mu.Unlock()
	if hold != nil {
		<-hold
	}
	p.mu.Lock()
	defer p.mu.Unlock()
	if p.refuse {
		return matches.Running{}, fmt.Errorf("refused")
	}
	p.keys[spec.MatchID] = spec.Key
	p.specs = append(p.specs, spec)
	return matches.Running{Address: "127.0.0.1:7801", Ended: p.ended, Stop: func() {}}, nil
}

// started is how many Matches it was asked for, and what for.
func (p *fakeProvider) started() []matches.Spec {
	p.mu.Lock()
	defer p.mu.Unlock()
	return append([]matches.Spec{}, p.specs...)
}

// player is one Client of the gateway's external protocol.
type player struct {
	t       *testing.T
	base    string
	session string
	user    uint64
}

func (p *player) call(method, path, key string, in any) (int, map[string]any) {
	p.t.Helper()
	var body io.Reader
	if in != nil {
		encoded, _ := json.Marshal(in)
		body = bytes.NewReader(encoded)
	}
	request, _ := http.NewRequest(method, p.base+path, body)
	if p.session != "" {
		request.Header.Set("Authorization", "Bearer "+p.session)
	}
	if key != "" {
		request.Header.Set("Idempotency-Key", key)
	}
	response, err := http.DefaultClient.Do(request)
	if err != nil {
		p.t.Fatalf("%s %s: %v", method, path, err)
	}
	defer response.Body.Close()
	var out map[string]any
	_ = json.NewDecoder(response.Body).Decode(&out)
	return response.StatusCode, out
}

func (p *player) must(method, path, key string, in any) map[string]any {
	p.t.Helper()
	status, out := p.call(method, path, key, in)
	if status != http.StatusOK {
		p.t.Fatalf("%s %s: %d %v", method, path, status, out)
	}
	return out
}

func (p *player) refused(method, path string, in any, wantStatus int, wantCode string) {
	p.t.Helper()
	status, out := p.call(method, path, "", in)
	if status != wantStatus || out["error"] != wantCode {
		p.t.Fatalf("%s %s: %d %v, want %d %s", method, path, status, out, wantStatus, wantCode)
	}
}

// settled reads the room until its start has settled (no longer starting)
// and gives that read.
func (p *player) settled(room map[string]any) map[string]any {
	p.t.Helper()
	deadline := time.Now().Add(5 * time.Second)
	for {
		view := p.must(http.MethodGet, roomPath(room, ""), "", nil)
		if view["state"] != "starting" || time.Now().After(deadline) {
			return view
		}
		time.Sleep(2 * time.Millisecond)
	}
}

// startAndWait starts the room (the owner) and reads it until the start has
// settled.
func (p *player) startAndWait(room map[string]any) map[string]any {
	p.t.Helper()
	if answer := p.must(http.MethodPost, roomPath(room, "start"), "", nil); answer["state"] != "starting" {
		p.t.Fatalf("the start answered %v, want the room starting", answer)
	}
	return p.settled(room)
}

func signIn(t *testing.T, s *Stack, device string) *player {
	t.Helper()
	return signInAs(t, s, map[string]string{"deviceId": device})
}

func signInAs(t *testing.T, s *Stack, request map[string]string) *player {
	t.Helper()
	p := &player{t: t, base: s.GatewayURL}
	out := p.must(http.MethodPost, "/v1/session", "", request)
	p.session = out["sessionToken"].(string)
	p.user = uint64(out["userId"].(float64))
	return p
}

func start(t *testing.T, provider matches.Provider) *Stack {
	t.Helper()
	s, err := Start(Config{Provider: provider, Capacity: 2, TeamRules: []string{"survival"}})
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(s.Close)
	return s
}

func roomPath(room map[string]any, action string) string {
	path := "/v1/rooms/" + strconv.FormatUint(uint64(room["id"].(float64)), 10)
	if action != "" {
		path += "/" + action
	}
	return path
}

func TestTwoPlayersCreateJoinReadyStartAndGetTheirTargets(t *testing.T) {
	provider := newFakeProvider()
	s := start(t, provider)
	host, guest := signIn(t, s, "device-host"), signIn(t, s, "device-guest")
	if host.user == guest.user {
		t.Fatalf("two devices got the same user %d", host.user)
	}

	room := host.must(http.MethodPost, "/v1/rooms", "create-1", map[string]string{"team_rules": "survival", "map": "pvp_training_v1"})
	listed := guest.must(http.MethodGet, "/v1/rooms", "", nil)["rooms"].([]any)
	if len(listed) != 1 || listed[0].(map[string]any)["team_rules"] != "survival" {
		t.Fatalf("the room list is %v, want the one survival room", listed)
	}
	guest.must(http.MethodPost, roomPath(room, "join"), "join-1", nil)
	host.must(http.MethodPost, roomPath(room, "ready"), "ready-1", map[string]bool{"ready": true})
	host.refused(http.MethodPost, roomPath(room, "start"), nil, http.StatusConflict, "not_all_ready")
	guest.must(http.MethodPost, roomPath(room, "ready"), "ready-2", map[string]bool{"ready": true})
	guest.refused(http.MethodPost, roomPath(room, "start"), nil, http.StatusForbidden, "not_owner")
	// The start answers at once (starting); the room says how it went.
	if answer := host.must(http.MethodPost, roomPath(room, "start"), "start-1", nil); answer["state"] != "starting" {
		t.Fatalf("the start answered %v, want the room starting", answer)
	}
	if started := host.settled(room); started["state"] != "started" {
		t.Fatalf("the started room is %v", started)
	}

	specs := provider.started()
	if len(specs) != 1 || specs[0].TeamRules != "survival" || specs[0].Map != "pvp_training_v1" || specs[0].Capacity != 2 {
		t.Fatalf("the provider was asked %+v, want one survival pvp_training_v1 Match of 2", specs)
	}
	spec := specs[0]
	if len(spec.Players) != 2 || spec.Players[0] == spec.Players[1] ||
		(spec.Players[0].UserID != host.user && spec.Players[1].UserID != host.user) ||
		(spec.Players[0].UserID != guest.user && spec.Players[1].UserID != guest.user) {
		t.Fatalf("the Match waits for %v, want the room's members %d and %d", spec.Players, host.user, guest.user)
	}
	for _, p := range []*player{host, guest} {
		view := p.must(http.MethodGet, roomPath(room, ""), "", nil)
		connect, ok := view["connect"].(map[string]any)
		if !ok {
			t.Fatalf("user %d's started room has no connect: %v", p.user, view)
		}
		if connect["server"] != "127.0.0.1:7801" || uint64(connect["userId"].(float64)) != p.user {
			t.Fatalf("user %d's target is %v", p.user, connect)
		}
		signed, err := hex.DecodeString(connect["token"].(string))
		if err != nil {
			t.Fatal(err)
		}
		if err := token.VerifyAdmission(spec.Key, signed, time.Now(), spec.MatchID, p.user); err != nil {
			t.Fatalf("user %d's token is refused by its Match: %v", p.user, err)
		}
	}
	if s.Matches.Running() != 1 {
		t.Fatalf("running Matches %d, want 1", s.Matches.Running())
	}
	close(provider.ended)
	deadline := time.Now().Add(2 * time.Second)
	for s.Matches.Running() != 0 && time.Now().Before(deadline) {
		time.Sleep(5 * time.Millisecond)
	}
	if s.Matches.Running() != 0 {
		t.Fatal("an ended Match is still counted as running")
	}
}

// Each player's name goes from the sign-in to the room and the Match: what the
// identity service made of it, the same in every step.
func TestTheNamesGoFromTheSignInToTheRoomAndTheMatch(t *testing.T) {
	provider := newFakeProvider()
	s := start(t, provider)
	host := signInAs(t, s, map[string]string{"deviceId": "device-host", "name": "  Host\u202e  の\u200bMac "})
	guest := signInAs(t, s, map[string]string{"deviceId": "device-guest", "name": "Guest"})
	room := host.must(http.MethodPost, "/v1/rooms", "", map[string]string{"team_rules": "survival", "map": "pvp_training_v1"})
	guest.must(http.MethodPost, roomPath(room, "join"), "", nil)
	want := map[uint64]string{host.user: "Host のMac", guest.user: "Guest"}
	for _, p := range []*player{host, guest} {
		members := p.must(http.MethodGet, roomPath(room, ""), "", nil)["members"].([]any)
		if len(members) != 2 {
			t.Fatalf("user %d sees members %v", p.user, members)
		}
		for _, m := range members {
			member := m.(map[string]any)
			if user := uint64(member["userId"].(float64)); member["name"] != want[user] {
				t.Fatalf("user %d sees member %d named %q, want %q", p.user, user, member["name"], want[user])
			}
		}
	}
	host.must(http.MethodPost, roomPath(room, "ready"), "", map[string]bool{"ready": true})
	guest.must(http.MethodPost, roomPath(room, "ready"), "", map[string]bool{"ready": true})
	host.startAndWait(room)
	specs := provider.started()
	if len(specs) != 1 || len(specs[0].Players) != 2 {
		t.Fatalf("the provider was asked %+v", specs)
	}
	for _, player := range specs[0].Players {
		if player.Name != want[player.UserID] {
			t.Fatalf("the Match is told user %d is named %q, want %q", player.UserID, player.Name, want[player.UserID])
		}
	}
}

func TestAStartedRoomCannotBeEntered(t *testing.T) {
	s := start(t, newFakeProvider())
	host, late := signIn(t, s, "host"), signIn(t, s, "late")
	room := host.must(http.MethodPost, "/v1/rooms", "", map[string]string{"team_rules": "survival", "map": "pvp_training_v1"})
	host.must(http.MethodPost, roomPath(room, "ready"), "", map[string]bool{"ready": true})
	host.startAndWait(room)
	late.refused(http.MethodPost, roomPath(room, "join"), nil, http.StatusConflict, "room_started")
	if rooms := late.must(http.MethodGet, "/v1/rooms", "", nil)["rooms"].([]any); len(rooms) != 0 {
		t.Fatalf("a started room is listed: %v", rooms)
	}
	if view := late.must(http.MethodGet, roomPath(room, ""), "", nil); view["connect"] != nil {
		t.Fatalf("a non-member sees a ticket: %v", view)
	}
}

func TestAFullRoomRefusesAJoin(t *testing.T) {
	s := start(t, newFakeProvider())
	a, b, c := signIn(t, s, "a"), signIn(t, s, "b"), signIn(t, s, "c")
	room := a.must(http.MethodPost, "/v1/rooms", "", map[string]string{"team_rules": "survival", "map": "pvp_training_v1"})
	b.must(http.MethodPost, roomPath(room, "join"), "", nil)
	c.refused(http.MethodPost, roomPath(room, "join"), nil, http.StatusConflict, "room_full")
}

func TestARefusedAllocationOpensTheRoomAgain(t *testing.T) {
	provider := newFakeProvider()
	provider.refuse = true
	s := start(t, provider)
	host := signIn(t, s, "host")
	room := host.must(http.MethodPost, "/v1/rooms", "", map[string]string{"team_rules": "survival", "map": "pvp_training_v1"})
	host.must(http.MethodPost, roomPath(room, "ready"), "", map[string]bool{"ready": true})
	// The start answers at once; the room opens again and says why, to every
	// member, until the next start.
	view := host.startAndWait(room)
	if view["state"] != "open" || view["start_error"] != "no_match_available" {
		t.Fatalf("after a refused allocation the room is %v, want open with start_error no_match_available", view)
	}
	provider.mu.Lock()
	provider.refuse = false
	provider.mu.Unlock()
	if answer := host.must(http.MethodPost, roomPath(room, "start"), "", nil); answer["start_error"] != nil {
		t.Fatalf("the next start still says the last one failed: %v", answer)
	}
	if view := host.settled(room); view["state"] != "started" || view["start_error"] != nil {
		t.Fatalf("the next start made the room %v, want started without start_error", view)
	}
}

// The start answers before the Match is up (a Match slow to come up holds
// nobody's request): every member reads the room starting, then started with
// their own connect. A start of a room already starting is the same start.
func TestTheStartAnswersBeforeTheMatchAndEveryMemberReadsIt(t *testing.T) {
	provider := newFakeProvider()
	provider.hold = make(chan struct{})
	s := start(t, provider)
	// The Match comes up when the test says so, or when it ends (a failure on the way leaves no Start held).
	release := sync.OnceFunc(func() { close(provider.hold) })
	t.Cleanup(release)
	host, guest := signIn(t, s, "host"), signIn(t, s, "guest")
	room := host.must(http.MethodPost, "/v1/rooms", "", map[string]string{"team_rules": "survival", "map": "pvp_training_v1"})
	guest.must(http.MethodPost, roomPath(room, "join"), "", nil)
	host.must(http.MethodPost, roomPath(room, "ready"), "", map[string]bool{"ready": true})
	guest.must(http.MethodPost, roomPath(room, "ready"), "", map[string]bool{"ready": true})
	if answer := host.must(http.MethodPost, roomPath(room, "start"), "first", nil); answer["state"] != "starting" {
		t.Fatalf("the start answered %v while the Match was coming up, want starting", answer)
	}
	if view := guest.must(http.MethodGet, roomPath(room, ""), "", nil); view["state"] != "starting" || view["connect"] != nil {
		t.Fatalf("the guest reads %v while the Match is coming up, want starting without a connect", view)
	}
	if again := host.must(http.MethodPost, roomPath(room, "start"), "second", nil); again["state"] != "starting" {
		t.Fatalf("a second start of the starting room answered %v, want the room starting", again)
	}
	release()
	for _, p := range []*player{host, guest} {
		if view := p.settled(room); view["state"] != "started" || view["connect"] == nil {
			t.Fatalf("user %d reads %v once the Match is up, want started with a connect", p.user, view)
		}
	}
	if specs := provider.started(); len(specs) != 1 {
		t.Fatalf("the provider was asked for %d Matches, want one", len(specs))
	}
}

func TestTheOwnerLeavingHandsTheRoomOn(t *testing.T) {
	s := start(t, newFakeProvider())
	host, guest := signIn(t, s, "host"), signIn(t, s, "guest")
	room := host.must(http.MethodPost, "/v1/rooms", "", map[string]string{"team_rules": "survival", "map": "pvp_training_v1"})
	guest.must(http.MethodPost, roomPath(room, "join"), "", nil)
	host.must(http.MethodPost, roomPath(room, "leave"), "", nil)
	if view := guest.must(http.MethodGet, roomPath(room, ""), "", nil); uint64(view["owner"].(float64)) != guest.user {
		t.Fatalf("the owner after the host left is %v, want %d", view["owner"], guest.user)
	}
	guest.must(http.MethodPost, roomPath(room, "leave"), "", nil)
	guest.refused(http.MethodGet, roomPath(room, ""), nil, http.StatusNotFound, "room_not_found")
}

func TestJoiningAnotherRoomMovesTheUser(t *testing.T) {
	s := start(t, newFakeProvider())
	a, b := signIn(t, s, "a"), signIn(t, s, "b")
	first := a.must(http.MethodPost, "/v1/rooms", "", map[string]string{"team_rules": "survival", "map": "pvp_training_v1"})
	b.must(http.MethodPost, roomPath(first, "join"), "", nil)
	second := b.must(http.MethodPost, "/v1/rooms", "", map[string]string{"team_rules": "survival", "map": "pvp_training_v1"})
	if view := a.must(http.MethodGet, roomPath(first, ""), "", nil); len(view["members"].([]any)) != 1 {
		t.Fatalf("the first room keeps the user who made another: %v", view["members"])
	}
	if roomPath(first, "") == roomPath(second, "") {
		t.Fatal("the second room has the first room's id")
	}
}

func TestAnIdempotencyKeyRepeatsTheFirstAnswer(t *testing.T) {
	s := start(t, newFakeProvider())
	host := signIn(t, s, "host")
	create := map[string]string{"team_rules": "survival", "map": "pvp_training_v1"}
	first := host.must(http.MethodPost, "/v1/rooms", "same", create)
	again := host.must(http.MethodPost, "/v1/rooms", "same", create)
	if first["id"] != again["id"] {
		t.Fatalf("the same key made rooms %v and %v", first["id"], again["id"])
	}
	other := host.must(http.MethodPost, "/v1/rooms", "other", create)
	if other["id"] == first["id"] {
		t.Fatal("another key repeated the first answer")
	}
	// Another user's same key is their own.
	guest := signIn(t, s, "guest")
	if mine := guest.must(http.MethodPost, "/v1/rooms", "same", create); mine["id"] == first["id"] {
		t.Fatal("another user's key repeated the host's answer")
	}
}

func TestTheGatewayRefusesWithoutAValidSession(t *testing.T) {
	s := start(t, newFakeProvider())
	anonymous := &player{t: t, base: s.GatewayURL}
	anonymous.refused(http.MethodGet, "/v1/rooms", nil, http.StatusUnauthorized, "no_session")
	anonymous.session = "forged.token"
	anonymous.refused(http.MethodGet, "/v1/rooms", nil, http.StatusUnauthorized, "invalid_session")
	signedIn := signIn(t, s, "someone")
	signedIn.refused(http.MethodGet, "/v1/rooms/1%2F..%2F..", nil, http.StatusBadRequest, "invalid_room")
	signedIn.refused(http.MethodPost, "/v1/rooms", map[string]string{"team_rules": "deathmatch", "map": "pvp_training_v1"}, http.StatusBadRequest, "unknown_team_rules")
	signedIn.refused(http.MethodPost, "/v1/rooms", map[string]any{"team_rules": "survival", "map": "pvp_training_v1", "extra": 1}, http.StatusBadRequest, "invalid_room")
}

func TestTheSameDeviceIsTheSameUser(t *testing.T) {
	s := start(t, newFakeProvider())
	if signIn(t, s, "device").user != signIn(t, s, "device").user {
		t.Fatal("one device signed in as two users")
	}
}

// The save is the Client's own file (save-loadout declaration 6.7): the Gateway has no save route.
func TestTheGatewayHasNoSaveRoute(t *testing.T) {
	s := start(t, newFakeProvider())
	p := signIn(t, s, "saver")
	p.refused(http.MethodGet, "/v1/saves/me", nil, http.StatusNotFound, "unknown_route")
	p.refused(http.MethodPut, "/v1/saves/me", map[string]any{"version": 1, "body": map[string]int{"kills": 99}}, http.StatusNotFound, "unknown_route")
}

func TestAMemberGetsAFreshTokenUntilTheMatchEnds(t *testing.T) {
	provider := newFakeProvider()
	now := time.Unix(1_900_000_000, 0)
	var mu sync.Mutex
	clock := func() time.Time { mu.Lock(); defer mu.Unlock(); return now }
	s, err := Start(Config{Provider: provider, Capacity: 2, TeamRules: []string{"survival"}, Now: clock})
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(s.Close)
	host := signIn(t, s, "host")
	room := host.must(http.MethodPost, "/v1/rooms", "", map[string]string{"team_rules": "survival", "map": "pvp_training_v1"})
	host.must(http.MethodPost, roomPath(room, "ready"), "", map[string]bool{"ready": true})
	host.startAndWait(room)
	spec := provider.started()[0]
	mu.Lock()
	now = now.Add(time.Hour) // long past the first token's expiry
	mu.Unlock()
	view := host.must(http.MethodGet, roomPath(room, ""), "", nil)
	signed, _ := hex.DecodeString(view["connect"].(map[string]any)["token"].(string))
	if err := token.VerifyAdmission(spec.Key, signed, clock(), spec.MatchID, host.user); err != nil {
		t.Fatalf("an hour into the Match the member's token is refused: %v", err)
	}
	// Only the Match's players get one.
	stranger := api.NewClient(s.MatchesURL)
	err = stranger.Call(context.Background(), http.MethodPost, "/internal/v1/matches/"+strconv.FormatUint(spec.MatchID, 10)+"/tickets",
		api.As(api.System), "", map[string]uint64{"userId": host.user + 100}, nil)
	var refused *api.Refused
	if !errors.As(err, &refused) || refused.Code != "not_player" {
		t.Fatalf("a token for a user the Match was not started for: %v, want not_player", err)
	}
	close(provider.ended)
	deadline := time.Now().Add(2 * time.Second)
	for s.Matches.Running() != 0 && time.Now().Before(deadline) {
		time.Sleep(5 * time.Millisecond)
	}
	host.refused(http.MethodGet, roomPath(room, ""), nil, http.StatusGone, "match_ended")
	host.refused(http.MethodGet, roomPath(room, ""), nil, http.StatusNotFound, "room_not_found")
}

func TestAnotherVersionIsToldTheVersions(t *testing.T) {
	s := start(t, newFakeProvider())
	p := signIn(t, s, "old-client")
	status, out := p.call(http.MethodGet, "/v2/rooms", "", nil)
	if status != http.StatusNotFound || out["error"] != "unsupported_version" || len(out["versions"].([]any)) != 1 {
		t.Fatalf("another version's path: %d %v", status, out)
	}
	p.refused(http.MethodGet, "/v1/nothing", nil, http.StatusNotFound, "unknown_route")
}
