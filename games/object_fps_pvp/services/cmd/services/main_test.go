package main

import (
	"os"
	"path/filepath"
	"slices"
	"testing"
)

// The shipped content: the rooms offer its team rules (team_rules/team_rules.json, in order) and its expeditions,
// which are their author's to change: there are some.
func TestTheRoomsOfferTheShippedTeamRulesAndExpeditions(t *testing.T) {
	content := filepath.Join("..", "..", "..", "..", "..", "assets", "object_fps_pvp")
	teamRules, err := teamRulesOf("", content)
	if err != nil {
		t.Fatal(err)
	}
	if !slices.Equal(teamRules, []string{"survival", "cooperation"}) {
		t.Fatalf("the shipped team rules are %v, want [survival cooperation]", teamRules)
	}
	maps, err := mapsOf("", content)
	if err != nil {
		t.Fatal(err)
	}
	if len(maps) == 0 {
		t.Fatalf("the shipped expeditions are %v", maps)
	}
	// --team-rules wins over the content; without either, any team rule.
	if given, _ := teamRulesOf("a,b", content); !slices.Equal(given, []string{"a", "b"}) {
		t.Fatalf("--team-rules a,b gives %v", given)
	}
	if none, _ := teamRulesOf("", ""); none != nil {
		t.Fatalf("no --team-rules and no --content gives %v, want none (any)", none)
	}
}

// The save service is gone (save-loadout declaration 6.7): "saves" is no service.
func TestThereIsNoSaveService(t *testing.T) {
	err := run("saves", nil)
	if err == nil || err.Error() != `unknown service "saves"` {
		t.Fatalf("services saves gives %v, want unknown service", err)
	}
}

// A room's map is an expedition (safehouse research #414, D17 A): the rooms
// offer the content's expedition ids, in order, not its arenas'.
func TestTheRoomsOfferTheContentsExpeditions(t *testing.T) {
	content := t.TempDir()
	write := func(path, text string) {
		if err := os.MkdirAll(filepath.Dir(filepath.Join(content, path)), 0o755); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(filepath.Join(content, path), []byte(text), 0o644); err != nil {
			t.Fatal(err)
		}
	}
	write("maps/arenas.json", `{"version": 1, "arenas": ["a.json"]}`)
	write("maps/a.json", `{"version": 5, "id": "some_arena"}`)
	write("expeditions/expeditions.json", `{"version": 1, "expeditions": ["trip.json", "home.json"]}`)
	write("expeditions/trip.json", `{"version": 1, "id": "trip", "legs": [{"arena": "some_arena"}]}`)
	write("expeditions/home.json", `{"version": 1, "id": "home", "legs": [{"arena": "some_arena"}]}`)
	maps, err := mapsOf("", content)
	if err != nil {
		t.Fatal(err)
	}
	if !slices.Equal(maps, []string{"trip", "home"}) {
		t.Fatalf("[pvp-exp-gw-maps] the rooms offer %v, want the expeditions [trip home]", maps)
	}
	write("expeditions/home.json", `{"version": 1, "legs": []}`)
	if _, err := mapsOf("", content); err == nil {
		t.Fatal("an expedition without an id was taken")
	}
}
