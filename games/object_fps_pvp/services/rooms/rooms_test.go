package rooms

import (
	"bytes"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"strings"
	"sync"
	"testing"
	"time"

	"gyo.local/object_fps_pvp/services/internal/api"
	"gyo.local/object_fps_pvp/services/matches"
)

func TestAStartRetriesAnUnansweredAllocationWithTheSameKey(t *testing.T) {
	var mu sync.Mutex
	var keys []string
	allocator := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path != "/internal/v1/matches" {
			// A read of the started room asks for a fresh ticket: not an
			// allocation.
			api.WriteJSON(w, http.StatusOK, matches.Ticket{Server: "127.0.0.1:1", UserID: 1, Token: "00"})
			return
		}
		mu.Lock()
		keys = append(keys, r.Header.Get(api.HeaderIdempotency))
		first := len(keys) == 1
		mu.Unlock()
		if first {
			// No answer: the connection drops, as a matches service that died
			// after starting the Match would.
			connection, _, _ := w.(http.Hijacker).Hijack()
			connection.Close()
			return
		}
		api.WriteJSON(w, http.StatusOK, matches.Allocation{MatchID: 3, Tickets: []matches.Ticket{{Server: "127.0.0.1:1", UserID: 1, Token: "00"}}})
	}))
	defer allocator.Close()
	service, err := New(Config{Matches: api.NewClient(allocator.URL)})
	if err != nil {
		t.Fatal(err)
	}
	handler := service.Handler()
	send := func(method, path, body string) map[string]any {
		request := httptest.NewRequest(method, path, strings.NewReader(body))
		request.Header.Set(api.HeaderUser, "1")
		recorder := httptest.NewRecorder()
		handler.ServeHTTP(recorder, request)
		var out map[string]any
		_ = json.Unmarshal(recorder.Body.Bytes(), &out)
		return out
	}
	room := send(http.MethodPost, "/internal/v1/rooms", `{"team_rules":"survival","map":"pvp_training_v1"}`)
	path := "/internal/v1/rooms/" + jsonID(room)
	send(http.MethodPost, path+"/ready", `{"ready":true}`)
	if answer := send(http.MethodPost, path+"/start", ""); answer["state"] != Starting {
		t.Fatalf("the start answered %v, want the room starting", answer)
	}
	started := send(http.MethodGet, path, "")
	for deadline := time.Now().Add(5 * time.Second); started["state"] == Starting && time.Now().Before(deadline); {
		time.Sleep(2 * time.Millisecond)
		started = send(http.MethodGet, path, "")
	}
	if started["state"] != Started {
		t.Fatalf("the start after one dropped allocation: %v", started)
	}
	mu.Lock()
	defer mu.Unlock()
	if len(keys) != 2 || keys[0] == "" || keys[0] != keys[1] {
		t.Fatalf("the allocation's keys were %q, want the same key twice", keys)
	}
}

func jsonID(room map[string]any) string {
	encoded, _ := json.Marshal(room["id"])
	return string(encoded)
}

func TestANameHeaderThatIsNotBase64urlIsTheInternalProtocolsFault(t *testing.T) {
	service, err := New(Config{Matches: api.NewClient("http://127.0.0.1:1")})
	if err != nil {
		t.Fatal(err)
	}
	handler := service.Handler()
	send := func(method, path, name string) (int, map[string]any) {
		request := httptest.NewRequest(method, path, strings.NewReader(`{"team_rules":"survival","map":"pvp_training_v1"}`))
		request.Header.Set(api.HeaderUser, "1")
		request.Header.Set(api.HeaderName, name)
		recorder := httptest.NewRecorder()
		handler.ServeHTTP(recorder, request)
		var out map[string]any
		_ = json.Unmarshal(recorder.Body.Bytes(), &out)
		return recorder.Code, out
	}
	_, room := send(http.MethodPost, "/internal/v1/rooms", "")
	for _, route := range []struct{ method, path string }{
		{http.MethodPost, "/internal/v1/rooms"},
		{http.MethodPost, "/internal/v1/rooms/" + jsonID(room) + "/join"},
		{http.MethodGet, "/internal/v1/rooms/" + jsonID(room)},
	} {
		if status, out := send(route.method, route.path, "not base64!"); status != http.StatusInternalServerError || out["error"] != "invalid_name_header" {
			t.Fatalf("%s %s with a bad name header: %d %v, want 500 invalid_name_header", route.method, route.path, status, out)
		}
	}
}

func TestARoomIDHasSixDigitsAndIsNoOtherRooms(t *testing.T) {
	// rand.Int reads three bytes a number here: 0, 0 again, then 1.
	random := bytes.NewReader([]byte{0, 0, 0, 0, 0, 0, 0, 0, 1})
	rooms := map[uint64]*room{}
	first, err := newRoomID(random, rooms)
	if err != nil || first != 100_000 {
		t.Fatalf("[room-id-six-digits] the smallest id: %d %v", first, err)
	}
	rooms[first] = &room{id: first}
	second, err := newRoomID(random, rooms)
	if err != nil || second != 100_001 {
		t.Fatalf("[room-id-taken] an id a room has was given again: %d %v", second, err)
	}
	// The largest offset, 899999 (0x0dbb9f).
	largest, err := newRoomID(bytes.NewReader([]byte{0x0d, 0xbb, 0x9f}), rooms)
	if err != nil || largest != 999_999 {
		t.Fatalf("[room-id-six-digits] the largest id: %d %v", largest, err)
	}
	if _, err := newRoomID(bytes.NewReader(nil), rooms); err == nil {
		t.Fatal("[room-id-no-random] no random bytes gave an id")
	}
}
