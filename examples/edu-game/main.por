# Camera-based educational game — POORIA XR example.
#
# "Find the marker": each round shows a target marker id; the player
# holds a marker in front of the camera and the game checks the decoded
# id. Correct: +10. Wrong marker: -3. No marker: neutral. Three rounds.
# All rules are pure POORIA so they run (and are tested) headlessly:
#   por run examples/edu-game/main.por
# On Android: choose Edu Game and hold markers in frame.

use "../../modules/Marker".

type GameState {
  score as Int,
  round as Int,
  target_id as Int,
  finished as Bool
}

function make_game() as GameState
  return GameState { score: 0, round: 1, target_id: 7, finished: false }.
end

# One frame result (decoded id, or -1). Returns the updated state.
function play(state as GameState, decoded_id as Int) as GameState
  let next as GameState be state.
  if state.finished then
    return state.
  end
  if decoded_id == state.target_id then
    set next.score to state.score + 10.
    print("round " + to_text(state.round) + ": found marker " + to_text(decoded_id) + " (+10)").
  else if decoded_id != -1 then
    if state.score >= 3 then
      set next.score to state.score - 3.
    else
      set next.score to 0.
    end
    print("round " + to_text(state.round) + ": wrong marker " + to_text(decoded_id) + " (-3)").
  else
    print("round " + to_text(state.round) + ": no marker yet").
  end
  if state.round >= 3 then
    set next.finished to true.
  end
  return next.
end

# Advance to the next target (scripted ids for the simulation).
function next_round(state as GameState, next_target as Int) as GameState
  let next as GameState be state.
  if not state.finished then
    set next.round to state.round + 1.
    set next.target_id to next_target.
  end
  return next.
end

let game as GameState be make_game().
set game to play(game, -1).
set game to play(game, 7).
set game to next_round(game, 42).
set game to play(game, 99).
set game to next_round(game, 3).
set game to play(game, 3).
print("final score: " + to_text(game.score) + " (finished: " + to_text(game.finished) + ")").
