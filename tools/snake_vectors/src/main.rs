//! Reference data for the C++ port of the snake AI: positions from self-play, with what the Rust engine says about each.
//!
//! One line per position, integers only:
//!   healthA healthB  nA (x y)*  nB (x y)*  nF (x y)*  maxDepth  move score nodes depth  eval
//!   myCells enemyCells myFoodTurn enemyFoodTurn myFood enemyFood  nChildren (move score ate)*
use std::fmt::Write;

use snake_ai::{
    AgentState, AiConfig, decide_move_debug,
    grid::Grid,
    heuristics::{eval_voronoi, evaluate},
    model::FastBody,
};
use snake_domain::{
    Direction, FoodSettings, GameState, LcgRng, Point, SimConfig, Snake, place_initial_standard_food, simulate_turn,
    standard_start_points,
};

const SIZE: i32 = 11;

struct Rng(u64);

impl Rng {
    fn below(&mut self, n: u64) -> u64 {
        self.0 = self.0.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let mut z = self.0;
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        (z ^ (z >> 31)) % n
    }
}

fn agent(snake: &Snake) -> AgentState {
    AgentState { body: FastBody::from_points(snake.body.iter().copied()), health: snake.health }
}

fn config(depth: usize) -> AiConfig {
    let mut cfg = AiConfig::default();
    cfg.max_depth = depth;
    cfg.runtime.threads = 1;
    cfg
}

fn code(dir: Direction) -> i32 {
    match dir {
        Direction::Up => 0,
        Direction::Down => 1,
        Direction::Left => 2,
        Direction::Right => 3,
    }
}

fn record(out: &mut String, me: &Snake, enemy: &Snake, health: [i32; 2], food: &[Point], depth: usize) {
    let (mut a, mut b) = (agent(me), agent(enemy));
    a.health = health[0];
    b.health = health[1];
    let _ = write!(out, "{} {}", a.health, b.health);
    for body in [&a.body, &b.body] {
        let _ = write!(out, " {}", body.len());
        for p in body.iter() {
            let _ = write!(out, " {} {}", p.x, p.y);
        }
    }
    let _ = write!(out, " {}", food.len());
    for p in food {
        let _ = write!(out, " {} {}", p.x, p.y);
    }

    let cfg = config(depth);
    let mut grid = Grid::<2, 128>::from_state(SIZE, SIZE, food, &a.body, &b.body);
    let value = evaluate(&mut grid, &a, &b, &cfg);
    let v = eval_voronoi(&mut grid, &a, &b).0;
    let d = decide_move_debug(a, b, food, SIZE, SIZE, &cfg);
    let _ = write!(out, " {depth} {} {} {} {} {value}", code(d.best_move), d.score, d.search_nodes, d.depth);
    let _ = write!(
        out,
        " {} {} {} {} {} {}",
        v.my_count, v.enemy_count, v.my_food_turn, v.en_food_turn, v.my_food, v.enemy_food
    );
    let _ = write!(out, " {}", d.root_children.len());
    for c in &d.root_children {
        let _ = write!(out, " {} {} {}", code(c.mv.dir), c.score, c.ate as i32);
    }
    out.push('\n');
}

fn safe_moves(state: &GameState, index: usize) -> Vec<Direction> {
    let head = state.board.snakes[index].body[0];
    Direction::ALL
        .into_iter()
        .filter(|&d| {
            let p = head.moved(d);
            p.x >= 0
                && p.y >= 0
                && p.x < SIZE
                && p.y < SIZE
                && !state.board.snakes.iter().any(|s| s.body.iter().take(s.body.len().saturating_sub(1)).any(|&c| c == p))
        })
        .collect()
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    let count: usize = args.get(1).and_then(|s| s.parse().ok()).unwrap_or(200);
    let seed: u64 = args.get(2).and_then(|s| s.parse().ok()).unwrap_or(1);
    let max_depth: u64 = args.get(3).and_then(|s| s.parse().ok()).unwrap_or(8);

    let mut rng = Rng(seed);
    let mut emitted = 0;
    let mut game = 0u32;
    while emitted < count {
        game += 1;
        // Every third game has plenty of food, for long snakes and crowded boards.
        let food = match game % 3 {
            0 => FoodSettings { initial_food: 8, minimum_food: 6, food_spawn_chance: 40 },
            1 => FoodSettings { initial_food: 3, minimum_food: 2, food_spawn_chance: 25 },
            _ => FoodSettings::default(),
        };
        let mut lcg = LcgRng::new(rng.below(u32::MAX as u64) as u32);
        let starts = standard_start_points(&mut lcg, SIZE, SIZE, 2).unwrap();
        let mut state = GameState {
            turn: 0,
            seed: 0,
            board: snake_domain::Board {
                width: SIZE,
                height: SIZE,
                food: Vec::new(),
                snakes: vec![
                    Snake::new("a", "a", vec![starts[0]; 3], 100),
                    Snake::new("b", "b", vec![starts[1]; 3], 100),
                ],
            },
        };
        place_initial_standard_food(&mut lcg, SIZE, SIZE, &state.board.snakes, &mut state.board.food, food);
        let player_depth = 1 + rng.below(4) as usize;
        let cfg = config(player_depth);

        while emitted < count && state.turn < 600 && state.board.snakes.iter().all(|s| s.alive) {
            if state.turn == 0 || rng.below(7) == 0 {
                let swap = rng.below(2) as usize;
                let (me, enemy) = (&state.board.snakes[swap], &state.board.snakes[1 - swap]);
                let mut health = [me.health, enemy.health];
                // Starvation edges are rare in play.
                if rng.below(6) == 0 {
                    health[rng.below(2) as usize] = 1 + rng.below(14) as i32;
                }
                let depth = if rng.below(25) == 0 { max_depth + 1 + rng.below(3) } else { 1 + rng.below(max_depth) };
                let mut line = String::new();
                record(&mut line, me, enemy, health, &state.board.food, depth as usize);
                print!("{line}");
                emitted += 1;
            }

            let mut intents = [Direction::Up; 2];
            for i in 0..2 {
                let (a, b) = (agent(&state.board.snakes[i]), agent(&state.board.snakes[1 - i]));
                intents[i] = decide_move_debug(a, b, &state.board.food, SIZE, SIZE, &cfg).best_move;
                let safe = safe_moves(&state, i);
                if !safe.is_empty() && rng.below(12) == 0 {
                    intents[i] = safe[rng.below(safe.len() as u64) as usize];
                }
            }
            simulate_turn(&mut state, &intents, &mut lcg, SimConfig::default());
        }
    }
}
