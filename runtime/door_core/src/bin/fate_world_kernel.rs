use door_core::{DoorBrick, DoorState, DoorSyncState, InteractInput, SetStateInput, TriggerZoneBrick, TriggerZoneState};
use serde::{Deserialize, Serialize};
use serde_json::{Value, json};
use std::io::{self, BufRead, Write};

#[derive(Deserialize)]
#[serde(tag = "op", rename_all = "snake_case")]
enum Request {
    Initialize {
        recipe: String,
        doors: Vec<bool>,
        #[serde(default)]
        trigger_zones: Vec<TriggerZoneConfig>,
    },
    SampleTriggerZones {
        samples: Vec<[f32; 3]>,
    },
    Interact {
        door: usize,
        actor: String,
        distance_m: Option<f32>,
    },
    ToggleLock {
        door: usize,
    },
    Snapshot,
    Shutdown,
    Restore {
        snapshot: Snapshot,
    },
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
#[serde(deny_unknown_fields)]
struct TriggerZoneConfig {
    id: String,
    center: [f32; 3],
    half_extents: [f32; 3],
    enabled: bool,
}

impl TriggerZoneConfig {
    fn valid(&self) -> bool {
        !self.id.is_empty() && self.id.len() <= 64 &&
            self.id.bytes().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'_' || c == b'-') &&
            self.center.iter().all(|x| x.is_finite() && x.abs() <= 100000.0) &&
            self.half_extents.iter().all(|x| x.is_finite() && *x >= 0.05 && *x <= 1000.0)
    }
    fn contains(&self, feet: [f32; 3]) -> bool {
        (0..3).all(|axis| (feet[axis] - self.center[axis]).abs() <= self.half_extents[axis])
    }
}

#[derive(Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
struct TriggerZoneSnapshot {
    config: TriggerZoneConfig,
    state: TriggerZoneState,
}

#[derive(Serialize, Deserialize)]
struct Snapshot {
    version: u32,
    recipe: String,
    doors: Vec<DoorState>,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    trigger_zones: Vec<TriggerZoneSnapshot>,
}

#[derive(Default)]
struct Session {
    recipe: String,
    doors: Vec<DoorBrick>,
    trigger_zones: Vec<(TriggerZoneConfig, TriggerZoneBrick)>,
}

fn create_door(index: usize, state: DoorState) -> DoorBrick {
    let mut door = DoorBrick::new("fate.door.basic", state);
    door.scene.entity_id = format!("door_{index}");
    door.scene.has_collision = door.state.has_collision;
    door.scene.has_trigger = door.state.has_trigger;
    door.scene.sync_state_from_protocol(if door.state.locked {
        DoorSyncState::Locked
    } else if door.state.open {
        DoorSyncState::Open
    } else {
        DoorSyncState::Closed
    });
    door
}

impl Session {
    fn dispatch(&mut self, request: Request) -> Result<Value, &'static str> {
        if self.recipe.is_empty() && !matches!(request, Request::Initialize { .. }) {
            return Err("initialize the kernel first");
        }
        match request {
            Request::Initialize { recipe, doors, trigger_zones } => {
                if recipe.is_empty() || !self.recipe.is_empty() {
                    return Err("expected one initialization with a nonempty recipe");
                }
                let mut ids = std::collections::HashSet::new();
                if trigger_zones.len() > 64 || !trigger_zones.iter().all(|z| z.valid() && ids.insert(&z.id)) {
                    return Err("invalid or duplicate trigger zone layout");
                }
                self.recipe = recipe;
                self.trigger_zones = trigger_zones.into_iter().map(|config| {
                    let brick = TriggerZoneBrick::new("fate.trigger_zone.basic", TriggerZoneState {
                        enabled: config.enabled, occupied: false, has_bounds: true,
                    });
                    (config, brick)
                }).collect();
                self.doors = doors
                    .into_iter()
                    .enumerate()
                    .map(|(index, locked)| {
                        create_door(
                            index,
                            DoorState {
                                enabled: true,
                                locked,
                                open: false,
                                has_collision: true,
                                has_trigger: true,
                            },
                        )
                    })
                    .collect();
                Ok(json!({"ok": true}))
            }
            Request::SampleTriggerZones { samples } => {
                if samples.is_empty() || samples.len() > 4 ||
                    !samples.iter().flatten().all(|v| v.is_finite()) || self.trigger_zones.is_empty() {
                    return Err("invalid trigger zone sample batch");
                }
                let mut edges = Vec::new();
                for (index, feet) in samples.into_iter().enumerate() {
                    for (config, brick) in &mut self.trigger_zones {
                        if let Some(event) = brick.sample_player_occupancy(config.contains(feet)) {
                            edges.push(json!({"id": config.id, "sample": index, "occupied": brick.state.occupied, "event": event}));
                        }
                    }
                }
                Ok(json!({"ok": true, "events": edges}))
            }
            Request::Interact {
                door,
                actor,
                distance_m,
            } => {
                let brick = self.doors.get_mut(door).ok_or("unknown door instance")?;
                brick.scene.update_actor_distance(distance_m.unwrap_or(0.0));
                let event = brick.interact(InteractInput { actor_id: actor });
                Ok(json!({"ok": true, "event": event, "state": brick.state}))
            }
            Request::ToggleLock { door } => {
                let brick = self.doors.get_mut(door).ok_or("unknown door instance")?;
                let event = brick.set_state(SetStateInput {
                    key: "locked".into(),
                    value: !brick.state.locked,
                });
                Ok(json!({"ok": true, "event": event, "state": brick.state}))
            }
            Request::Shutdown => Ok(json!({"ok": true})),
            Request::Snapshot => Ok(json!({
                "ok": true,
                "snapshot": Snapshot {
                    version: if self.trigger_zones.is_empty() { 1 } else { 2 },
                    recipe: self.recipe.clone(),
                    doors: self.doors.iter().map(|door| door.state.clone()).collect(),
                    trigger_zones: self.trigger_zones.iter().map(|(config, brick)| TriggerZoneSnapshot {
                        config: config.clone(), state: brick.state.clone(),
                    }).collect(),
                }
            })),
            Request::Restore { snapshot } => {
                if snapshot.version != (if self.trigger_zones.is_empty() { 1 } else { 2 })
                    || snapshot.recipe != self.recipe
                    || snapshot.doors.len() != self.doors.len()
                    || snapshot.trigger_zones.len() != self.trigger_zones.len()
                    || !snapshot.trigger_zones.iter().zip(&self.trigger_zones).all(|(saved, (config, _))|
                        saved.config == *config && saved.state.enabled == config.enabled &&
                        saved.state.has_bounds && (config.enabled || !saved.state.occupied))
                {
                    return Err("snapshot does not match the running recipe");
                }
                for (saved, (_, brick)) in snapshot.trigger_zones.into_iter().zip(&mut self.trigger_zones) {
                    brick.state = saved.state;
                }
                self.doors = snapshot
                    .doors
                    .into_iter()
                    .enumerate()
                    .map(|(index, state)| create_door(index, state))
                    .collect();
                Ok(json!({"ok": true}))
            }
        }
    }
}

fn main() -> io::Result<()> {
    let mut session = Session::default();
    let mut output = io::stdout().lock();
    for line in io::stdin().lock().lines() {
        let response = match serde_json::from_str(&line?) {
            Ok(Request::Shutdown) => break,
            Ok(request) => session
                .dispatch(request)
                .unwrap_or_else(|error| json!({"ok": false, "error": error})),
            Err(error) => json!({"ok": false, "error": error.to_string()}),
        };
        serde_json::to_writer(&mut output, &response)?;
        writeln!(output)?;
        output.flush()?;
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn zone(id: &str, center: f32, enabled: bool) -> TriggerZoneConfig {
        TriggerZoneConfig { id: id.into(), center: [center, 0.0, 0.0],
            half_extents: [1.0, 1.0, 1.0], enabled }
    }
    fn initialize(triggers: Vec<TriggerZoneConfig>) -> Request {
        Request::Initialize { recipe: "route".into(), doors: vec![true], trigger_zones: triggers }
    }
    fn samples(rows: &[f32]) -> Request {
        Request::SampleTriggerZones { samples: rows.iter().map(|x| [*x, 0.0, 0.0]).collect() }
    }
    fn restore(value: Value) -> Request {
        Request::Restore { snapshot: serde_json::from_value(value).unwrap() }
    }

    #[test]
    fn trigger_edges_are_authoritative_ordered_and_restore_exact_layout() {
        let mut s=Session::default();
        assert!(s.dispatch(initialize(vec![zone("a",0.0,true),zone("a",2.0,true)])).is_err());
        let mut invalid=zone("bad",0.0,true);
        invalid.half_extents[1]=0.0;
        assert!(s.dispatch(initialize(vec![invalid])).is_err());
        let config=vec![zone("a",0.0,true),zone("b",0.5,true),zone("disabled",0.0,false)];
        assert!(s.dispatch(initialize(config.clone())).is_ok());
        let prior=s.dispatch(Request::Snapshot).unwrap();
        assert_eq!(prior["snapshot"]["version"],2);
        let first=s.dispatch(samples(&[-3.0,0.0,0.0])).unwrap();
        assert_eq!(first["events"].as_array().unwrap().len(),2);
        assert_eq!(first["events"][0]["id"],"a");
        assert_eq!(first["events"][1]["id"],"b");
        for event in first["events"].as_array().unwrap() {
            assert_eq!(event["sample"],1);
            assert_eq!(event["occupied"],true);
            assert_eq!(event["event"]["event"],"OnStateChanged");
        }
        let held=s.dispatch(Request::Snapshot).unwrap();
        assert_eq!(s.dispatch(samples(&[0.0,0.0])).unwrap()["events"],json!([]));
        assert!(s.dispatch(Request::SampleTriggerZones{samples:vec![[0.0,0.0,0.0],[f32::NAN,0.0,0.0]]}).is_err());
        assert_eq!(s.dispatch(Request::Snapshot).unwrap(),held);
        let left=s.dispatch(samples(&[1.2,3.0,3.0])).unwrap();
        assert_eq!(left["events"].as_array().unwrap().len(),2);
        assert_eq!(left["events"][0]["id"],"a");
        assert_eq!(left["events"][0]["sample"],0);
        assert_eq!(left["events"][0]["occupied"],false);
        assert_eq!(left["events"][1]["id"],"b");
        assert_eq!(left["events"][1]["sample"],1);
        assert_eq!(s.dispatch(Request::Snapshot).unwrap(),prior);
        assert!(s.dispatch(restore(held["snapshot"].clone())).is_ok());
        assert_eq!(s.dispatch(samples(&[0.0])).unwrap()["events"],json!([]));
        let mut tamper=held["snapshot"].clone();
        tamper["trigger_zones"][0]["config"]["center"][0]=json!(2.0);
        assert!(s.dispatch(restore(tamper)).is_err());
        let mut tamper=held["snapshot"].clone();
        tamper["trigger_zones"][2]["state"]["occupied"]=json!(true);
        assert!(s.dispatch(restore(tamper)).is_err());
        assert_eq!(s.dispatch(Request::Snapshot).unwrap(),held);
        let mut restarted=Session::default();
        assert!(restarted.dispatch(initialize(config)).is_ok());
        assert!(restarted.dispatch(restore(held["snapshot"].clone())).is_ok());
        assert_eq!(restarted.dispatch(samples(&[0.0])).unwrap()["events"],json!([]));
        assert_eq!(restarted.dispatch(Request::Snapshot).unwrap(),held);
    }

    #[test]
    fn door_only_snapshot_is_legacy_v1_exact_without_trigger_field() {
        let mut s=Session::default();
        s.dispatch(initialize(vec![])).unwrap();
        let snapshot=s.dispatch(Request::Snapshot).unwrap();
        assert_eq!(snapshot,json!({"ok":true,"snapshot":{"version":1,"recipe":"route",
            "doors":[{"enabled":true,"locked":true,"open":false,"has_collision":true,"has_trigger":true}]}}));
        assert!(!snapshot["snapshot"].as_object().unwrap().contains_key("trigger_zones"));
        assert!(s.dispatch(samples(&[0.0])).is_err());
        assert!(s.dispatch(restore(snapshot["snapshot"].clone())).is_ok());
        assert_eq!(s.dispatch(Request::Snapshot).unwrap(),snapshot);
    }

    #[test]
    fn initialized_recipe_can_have_no_door_bricks() {
        let mut session = Session::default();
        assert!(session.dispatch(Request::Snapshot).is_err());
        assert!(session.dispatch(Request::Initialize {
            recipe: String::new(),
            doors: vec![], trigger_zones: vec![],
        }).is_err());
        let initialized = session.dispatch(Request::Initialize {
            recipe: "ordinary-scene".into(),
            doors: vec![], trigger_zones: vec![],
        }).unwrap();
        assert_eq!(initialized["ok"], true);
        let snapshot = session.dispatch(Request::Snapshot).unwrap();
        assert_eq!(snapshot["snapshot"]["recipe"], "ordinary-scene");
        assert_eq!(snapshot["snapshot"]["doors"], json!([]));
        assert!(session.dispatch(Request::ToggleLock { door: 0 }).is_err());
        assert!(session.dispatch(Request::Interact {
            door: 0,
            actor: "player".into(),
            distance_m: None,
        }).is_err());
        assert!(session.dispatch(Request::Restore {
            snapshot: serde_json::from_value(snapshot["snapshot"].clone()).unwrap(),
        }).is_ok());
        assert!(session.dispatch(Request::Initialize {
            recipe: "second-scene".into(),
            doors: vec![false], trigger_zones: vec![],
        }).is_err());
    }
}
