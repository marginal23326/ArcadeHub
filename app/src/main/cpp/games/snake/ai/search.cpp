#include "games/snake/ai/search.h"

#include <algorithm>
#include <climits>
#include <cstring>

namespace snake::ai {
namespace {

constexpr int kMaxExtensions = 5;
constexpr int kContactDistance = 2;    // heads this close at a leaf can clash next turn
constexpr int kContactExtensions = 1;  // contact extends only the first time on a line
constexpr int kScoreMin = -2'000'000'000;
constexpr int kScoreMax = 2'000'000'000;
constexpr uint64_t kPollNodes = 512;

enum class Result { Continue, Win, Loss, Draw };

int tailIfFreed(const Body& body) {
    const int size = body.size();
    const int tail = body.tail();
    return size == 1 || body.at(size - 2) != tail ? tail : -1;
}

bool starves(const Position& pos, int health, Move move) { return health <= 1 && !pos.food.test(move.cell); }

Result resolveTurn(const Position& pos, const Agent& me, const Agent& enemy, Move mine, Move theirs) {
    const bool myEats = pos.food.test(mine.cell);
    const bool theirEats = pos.food.test(theirs.cell);
    bool meDead = starves(pos, me.health, mine);
    bool themDead = starves(pos, enemy.health, theirs);
    if (mine.cell == theirs.cell) {
        // Head-on: the longer snake, growth included, survives.
        const int myLen = me.body.size() + myEats;
        const int theirLen = enemy.body.size() + theirEats;
        meDead |= myLen <= theirLen;
        themDead |= theirLen <= myLen;
    } else {
        // A snake that eats keeps its tail.
        meDead |= theirEats && mine.cell == enemy.body.tail();
        themDead |= myEats && theirs.cell == me.body.tail();
    }
    if (meDead) return themDead ? Result::Draw : Result::Loss;
    return themDead ? Result::Win : Result::Continue;
}

int decidedScore(Result result, int depth, const Weights& w) {
    if (result == Result::Win) return w.win + depth;
    if (result == Result::Loss) return w.loss - depth;
    return w.draw;
}

bool isDecided(int score, const Weights& w) { return std::abs(score) >= std::abs(w.win) / 10 * 9; }
bool isProvenLoss(int score, const Weights& w) { return score < 0 && isDecided(score, w); }

// Decided scores are left alone; the rest saturate instead of wrapping.
int applyBonus(int score, int bonus, const Weights& w) {
    if (bonus == 0 || isDecided(score, w)) return score;
    int out;
    return __builtin_add_overflow(score, bonus, &out) ? (bonus > 0 ? INT_MAX : INT_MIN) : out;
}
int removeBonus(int bound, int bonus, const Weights& w) {
    if (bonus == 0 || isDecided(bound, w)) return bound;
    int out;
    return __builtin_sub_overflow(bound, bonus, &out) ? (bonus > 0 ? INT_MIN : INT_MAX) : out;
}

// Worth of an eat, larger the earlier it comes: `depth` is the plies still to search
// below it. Divides in 32 bits when it can; 64-bit division is a slow call on ARMv7.
int eatReward(int depth, const Weights& w) {
    const int64_t percent =
        static_cast<int64_t>(w.eatReward) * (100 + static_cast<int64_t>(w.eatUrgency) * depth);
    const auto narrow = static_cast<int32_t>(percent);
    return narrow == percent ? narrow / 100 : static_cast<int>(percent / 100);
}
int eatBonus(bool myAte, bool theirAte, int reward) {
    return (static_cast<int>(myAte) - static_cast<int>(theirAte)) * reward;
}

}  // namespace

Search::Search(const Evaluator& eval, const Zobrist& zobrist, Table& table)
    : eval_(eval), zobrist_(zobrist), table_(table) {}

bool Search::poll() {
    if (rootDepth_ > 1 && ((cancel_ && cancel_->load(std::memory_order_relaxed)) ||
                           (deadline_ != Clock::time_point{} && Clock::now() >= deadline_))) {
        aborted_ = true;
    }
    return aborted_;
}

// Occupied cells, less the tails that will have left when the heads arrive.
Bits Search::blocked() const {
    Bits cells = pos_->occupied();
    for (const Agent* agent : agents_) {
        const int tail = tailIfFreed(agent->body);
        if (tail >= 0) cells.reset(tail);
    }
    return cells;
}

MoveList Search::safeMoves(int side, const Bits& blocked) const {
    MoveList list;
    const int head = agents_[side]->body.head();
    for (int dir = 0; dir < 4; ++dir) {
        const int cell = kGeometry.step[head][dir];
        if (cell < 0 || blocked.test(cell)) continue;
        list.push({static_cast<uint8_t>(cell), static_cast<uint8_t>(dir)});
    }
    return list;
}

// The hint first, then history, then (only to split ties) nearer food and centre.
void Search::order(MoveList& list, int head, const int* history, int hint) const {
    if (list.count < 2) return;
    // Ascending: 0 for the hint, then from the best history score down.
    uint32_t rank[4];
    for (int i = 0; i < list.count; ++i) {
        const int dir = list.moves[i].dir;
        rank[i] = dir == hint ? 0u : 0x80000000u - static_cast<uint32_t>(history[head * 4 + dir]);
    }
    // An insertion sort stops next to an equal key, so ties show up on the way.
    uint32_t split[4] = {};
    bool tied = false;
    const auto sort = [&] {
        for (int i = 1; i < list.count; ++i) {
            for (int j = i; j > 0; --j) {
                tied |= rank[j - 1] == rank[j];
                if (rank[j - 1] < rank[j] || (rank[j - 1] == rank[j] && split[j - 1] <= split[j])) break;
                std::swap(rank[j - 1], rank[j]);
                std::swap(split[j - 1], split[j]);
                std::swap(list.moves[j - 1], list.moves[j]);
            }
        }
    };
    sort();
    if (!tied) return;

    int food[4] = {1000, 1000, 1000, 1000};
    pos_->food.forEach([&](int cell) {
        for (int i = 0; i < list.count; ++i) food[i] = std::min(food[i], manhattan(list.moves[i].cell, cell));
    });
    for (int i = 0; i < list.count; ++i) {
        const int cell = list.moves[i].cell;
        const int center =
            std::abs(2 * kGeometry.x[cell] - kBoardSize) + std::abs(2 * kGeometry.y[cell] - kBoardSize);
        split[i] = static_cast<uint32_t>(food[i]) << 11 | static_cast<uint32_t>(center);
    }
    sort();
}

uint64_t Search::makeMove(int side, Move move, uint64_t hash) {
    Position& pos = *pos_;
    Agent& agent = *agents_[side];
    const int cell = move.cell;
    const int original = pos.get(cell);
    const bool ate = original == kFood;
    const int health = ate ? Snake::kMaxHealth : agent.health - 1;
    const int piece = kMine + side;

    hash ^= zobrist_.ofHealth(side, agent.health) ^ zobrist_.ofHealth(side, health) ^
            zobrist_.ends(side, agent.body) ^ zobrist_.piece[cell][original] ^ zobrist_.piece[cell][piece];
    agent.health = health;
    agent.body.pushFront(cell);
    if (!ate) {
        const int tail = agent.body.popBack();
        if (tail != cell && pos.get(tail) == piece) {
            pos.remove(tail, piece);
            hash ^= zobrist_.piece[tail][piece];
        }
    }
    pos.assign(cell, piece);
    return hash ^ zobrist_.ends(side, agent.body);
}

Search::Saved Search::save() const {
    return {pos_->food,
            {pos_->bodies[0], pos_->bodies[1]},
            {agents_[0]->body.mark(), agents_[1]->body.mark()},
            {agents_[0]->health, agents_[1]->health}};
}

void Search::restore(const Saved& saved) {
    pos_->food = saved.food;
    for (int side = 0; side < 2; ++side) {
        pos_->bodies[side] = saved.bodies[side];
        agents_[side]->body.rewind(saved.marks[side]);
        agents_[side]->health = saved.health[side];
    }
}

int Search::searchTurn(Move mine, Move theirs, int depth, int alpha, int beta, uint64_t hash, int qDepth) {
    const Saved before = save();
    hash = makeMove(0, mine, hash);
    hash = makeMove(1, theirs, hash);
    const int score = node(depth, alpha, beta, hash, qDepth);
    restore(before);
    return score;
}

int Search::worstReply(const Reply& query, int& replyDir) {
    const Weights& w = eval_.weights();
    const Agent& me = *agents_[0];
    const Agent& enemy = *agents_[1];
    const bool myAte = pos_->food.test(query.mine.cell);
    const int reward = eatReward(query.depth, w);
    const int count = query.replies->count;

    Move order[4];
    std::copy(query.replies->moves, query.replies->moves + count, order);
    // Only the reply onto my cell can be decided without searching: first when it
    // beats or draws me, last when it loses to me.
    for (int i = 0; i < count; ++i) {
        if (order[i].cell != query.mine.cell) continue;
        const Result result = resolveTurn(*pos_, me, enemy, query.mine, order[i]);
        if (result == Result::Loss || result == Result::Draw) std::rotate(order, order + i, order + i + 1);
        else if (result == Result::Win) std::rotate(order + i, order + i + 1, order + count);
        break;
    }

    int worst = kScoreMax;
    int beta = query.beta;
    replyDir = order[0].dir;
    for (int i = 0; i < count; ++i) {
        const Move reply = order[i];
        const Result result = resolveTurn(*pos_, me, enemy, query.mine, reply);
        int score;
        if (result != Result::Continue) {
            score = decidedScore(result, query.depth, w);
        } else {
            const int bonus = eatBonus(myAte, pos_->food.test(reply.cell), reward);
            score = searchTurn(query.mine, reply, query.depth - 1, removeBonus(query.alpha, bonus, w),
                               removeBonus(beta, bonus, w), query.hash, query.qDepth);
            if (aborted_) break;
            score = applyBonus(score, bonus, w);
        }
        if (score < worst) {
            worst = score;
            replyDir = reply.dir;
        }
        if (worst <= query.alpha) break;
        beta = std::min(beta, worst);
    }
    return worst;
}

bool Search::extendLeaf(int qDepth) const {
    const Body& mine = agents_[0]->body;
    const Body& theirs = agents_[1]->body;
    if (qDepth < kContactExtensions && manhattan(mine.head(), theirs.head()) <= kContactDistance) return true;
    if (mine.size() < kDenseLength || theirs.size() < kDenseLength) return false;
    const Bits closed = blocked();
    return safeMoves(0, closed).count <= 2 || safeMoves(1, closed).count <= 2;
}

int Search::node(int depth, int alpha, int beta, uint64_t hash, int qDepth) {
    if ((++nodes_ & (kPollNodes - 1)) == 0) poll();
    if (aborted_) return 0;  // every caller checks and unwinds

    const Weights& w = eval_.weights();
    const int originalAlpha = alpha;
    Entry entry;
    const bool found = table_.probe(hash, entry);
    const bool isRoot = depth == rootDepth_;

    // A score from an earlier iteration that had spent more extensions on the way
    // here looked less far ahead than a fresh search would; only its moves count.
    if (!isRoot && found && entry.depth >= depth &&
        !(entry.iteration < std::min(rootDepth_, 255) && entry.qUsed > qDepth)) {
        if (entry.bound == Bound::Exact) return entry.score;
        if (entry.bound == Bound::Lower) alpha = std::max(alpha, entry.score);
        else beta = std::min(beta, entry.score);
        if (alpha >= beta) return entry.score;
    }

    Agent& me = *agents_[0];
    Agent& enemy = *agents_[1];
    if (me.health <= 0) return w.loss - depth;
    if (enemy.health <= 0) return w.win + depth;

    if (depth == 0) {
        if (rootDepth_ >= 2 && qDepth < kMaxExtensions && extendLeaf(qDepth)) {
            return node(1, alpha, beta, hash, qDepth + 1);
        }
        const int score = eval_.evaluate(*pos_, me, enemy);
        table_.store(hash, 0, score, Bound::Exact, kNoDir, kNoDir, rootDepth_, qDepth);
        return score;
    }

    const Bits closed = blocked();
    MoveList mine = safeMoves(0, closed);
    MoveList theirs = safeMoves(1, closed);

    if (mine.count == 0) {
        for (int i = 0; i < theirs.count; ++i) {
            if (!starves(*pos_, enemy.health, theirs.moves[i])) return w.loss - depth;
        }
        return w.draw;
    }

    const int myHead = me.body.head();
    const int theirHead = enemy.body.head();
    const int hint = isRoot && rootFirst_ != kNoDir ? rootFirst_ : found ? entry.move : kNoDir;
    order(mine, myHead, history_[0], hint);
    order(theirs, theirHead, history_[1], found ? entry.reply : kNoDir);

    if (theirs.count == 0) {
        // The enemy is dead whatever it does; I only must not starve too.
        for (int i = 0; i < mine.count; ++i) {
            if (starves(*pos_, me.health, mine.moves[i])) continue;
            if (isRoot) current_.move = mine.moves[i].dir;
            return w.win + depth;
        }
        if (isRoot) current_.move = mine.moves[0].dir;
        return w.draw;
    }

    Move bestMove = mine.moves[0];
    int bestReply = theirs.moves[0].dir;
    int best = kScoreMin;
    int cutAt = -1;

    for (int i = 0; i < mine.count; ++i) {
        const Move move = mine.moves[i];
        const bool ate = pos_->food.test(move.cell);
        Reply query{move, &theirs, depth, alpha, beta, hash, qDepth};
        int reply;
        int score;
        if (i == 0) {
            score = worstReply(query, reply);
        } else {
            query.beta = alpha + 1;
            score = worstReply(query, reply);
            if (score > alpha && score < beta) {
                query.beta = beta;
                score = worstReply(query, reply);
            }
        }
        if (aborted_) break;

        if (isRoot) current_.children[current_.childCount++] = {static_cast<Dir>(move.dir), score, ate};
        if (score > best) {
            best = score;
            bestMove = move;
            bestReply = reply;
        }
        alpha = std::max(alpha, best);
        if (alpha >= beta) {
            cutAt = i;
            break;
        }
    }

    if (aborted_) {
        // Only the root reads this, and only for moves searched in full.
        if (isRoot && best > kScoreMin) current_.move = bestMove.dir;
        return best;
    }

    const int reward = depth * depth;
    for (int i = 0; i < cutAt; ++i) history_[0][myHead * 4 + mine.moves[i].dir] -= reward;
    history_[0][myHead * 4 + bestMove.dir] += reward;
    history_[1][theirHead * 4 + bestReply] += reward;

    const Bound bound = best <= originalAlpha ? Bound::Upper : best >= beta ? Bound::Lower : Bound::Exact;
    table_.store(hash, depth, best, bound, bestMove.dir, static_cast<uint8_t>(bestReply), rootDepth_, qDepth);
    if (isRoot) current_.move = bestMove.dir;
    return best;
}

// In a proven loss every move scores alike against best play, so pick the one that
// leaves the most replies where an imperfect enemy lets me out.
int Search::preferHopeful(const RootResult& root, uint64_t hash) {
    const Weights& w = eval_.weights();
    const int depth = rootDepth_;
    if (root.move < 0 || depth == 0 || !isProvenLoss(root.score, w)) return root.move;

    const Bits closed = blocked();
    const MoveList mine = safeMoves(0, closed);
    const MoveList theirs = safeMoves(1, closed);
    if (mine.count < 2 || theirs.count < 2) return root.move;

    MoveList candidates;
    for (int i = 0; i < mine.count; ++i) {
        if (mine.moves[i].dir == root.move) candidates.push(mine.moves[i]);
    }
    for (int i = 0; i < mine.count; ++i) {
        if (mine.moves[i].dir != root.move) candidates.push(mine.moves[i]);
    }

    int bestDir = root.move;
    int bestHope = INT_MIN, bestWorst = INT_MIN;
    for (int i = 0; i < candidates.count; ++i) {
        const Move move = candidates.moves[i];
        const bool myAte = pos_->food.test(move.cell);
        int hope = 0;
        int worst = kScoreMax;
        for (int j = 0; j < theirs.count; ++j) {
            const Move reply = theirs.moves[j];
            const Result result = resolveTurn(*pos_, *agents_[0], *agents_[1], move, reply);
            int score;
            if (result != Result::Continue) {
                score = decidedScore(result, depth, w);
                hope += result == Result::Win ? 2 : result == Result::Draw ? 1 : 0;
            } else {
                const int bonus = eatBonus(myAte, pos_->food.test(reply.cell), eatReward(depth, w));
                const int child = searchTurn(move, reply, depth - 1, kScoreMin, kScoreMax, hash, 0);
                if (aborted_) return root.move;
                hope += isProvenLoss(child, w) ? 0 : child == w.draw ? 1 : 2;
                score = applyBonus(child, bonus, w);
            }
            worst = std::min(worst, score);
        }
        if (hope > bestHope || (hope == bestHope && worst > bestWorst)) {
            bestDir = move.dir;
            bestHope = hope;
            bestWorst = worst;
        }
    }
    return bestDir;
}

RootResult Search::run(Position& pos, Agent& me, Agent& enemy, int maxDepth, Clock::time_point deadline,
                       const std::atomic<bool>* cancel) {
    pos_ = &pos;
    agents_[0] = &me;
    agents_[1] = &enemy;
    deadline_ = deadline;
    cancel_ = cancel;
    nodes_ = 0;
    aborted_ = false;
    rootFirst_ = kNoDir;
    std::memset(history_, 0, sizeof(history_));

    const uint64_t hash = zobrist_.hash(pos, me, enemy);
    const bool timed = deadline != Clock::time_point{};
    const bool onlyMove = timed && safeMoves(0, blocked()).count < 2;
    const Weights& w = eval_.weights();

    RootResult done;
    for (int depth = 1;;) {
        rootDepth_ = depth;
        rootFirst_ = done.move >= 0 ? done.move : kNoDir;
        current_ = RootResult{};
        current_.score = node(depth, kScoreMin, kScoreMax, hash, 0);
        current_.depth = depth;
        if (aborted_ && done.depth > 0) {
            // The previous best went first, so whatever finished best is at least
            // as good at the new depth.
            if (current_.move >= 0) {
                done.move = current_.move;
                done.score = current_.score;
            }
            rootDepth_ = done.depth;
            done.timedOut = true;
            break;
        }
        done = current_;
        const bool forcedWin = done.score > 0 && isDecided(done.score, w);
        const bool settled = timed && depth >= 2 && (onlyMove || isProvenLoss(done.score, w));
        if (depth >= maxDepth || forcedWin || settled) break;
        // At a fixed depth the second to last iteration is skipped.
        depth = depth + 2 == maxDepth && !timed ? maxDepth : depth + 1;
    }

    aborted_ = false;
    cancel_ = nullptr;
    done.move = preferHopeful(done, hash);
    return done;
}

}  // namespace snake::ai
