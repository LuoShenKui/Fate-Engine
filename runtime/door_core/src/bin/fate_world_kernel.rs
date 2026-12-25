use door_core::{DoorBrick, DoorState, DoorSyncState, InteractInput, SetStateInput};
use serde::{Deserialize, Serialize};
use serde_json::{Value, json};
use std::io::{self, BufRead, Write};

#[derive(Deserialize)]
#[serde(tag = "op", rename_all = "snake_case")]
enum Request {
    Initialize {
        recipe: String,
        doors: Vec<bool>,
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

#[derive(Serialize, Deserialize)]
struct Snapshot {
    version: u32,
    recipe: String,
    doors: Vec<DoorState>,
}

#[derive(Default)]
struct Session {
    recipe: String,
    doors: Vec<DoorBrick>,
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
            Request::Initialize { recipe, doors } => {
                if recipe.is_empty() || !self.recipe.is_empty() {
                    return Err("expected one initialization with a nonempty recipe");
                }
                self.recipe = recipe;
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
                    version: 1,
                    recipe: self.recipe.clone(),
                    doors: self.doors.iter().map(|door| door.state.clone()).collect(),
                }
            })),
            Request::Restore { snapshot } => {
                if snapshot.version != 1
                    || snapshot.recipe != self.recipe
                    || snapshot.doors.len() != self.doors.len()
                {
                    return Err("snapshot does not match the running recipe");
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

    #[test]
    fn initialized_recipe_can_have_no_door_bricks() {
        let mut session = Session::default();
        assert!(session.dispatch(Request::Snapshot).is_err());
        assert!(session.dispatch(Request::Initialize {
            recipe: String::new(),
            doors: vec![],
        }).is_err());
        let initialized = session.dispatch(Request::Initialize {
            recipe: "ordinary-scene".into(),
            doors: vec![],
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
            doors: vec![false],
        }).is_err());
    }
}
