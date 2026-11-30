// AHC 道しるべ テンプレ: beam_grid.cpp — グリッドのコイン集めで学ぶ 貪欲 → ビームサーチ → chokudaiサーチ
//
// 例題（説明用の架空の問題）:
//   N×N のマスに 0〜9 のコインがある。(sy, sx) から出発し、ちょうど T 手、上下左右に 1 マスずつ動く。
//   初めて入ったマスのコインを得る（同じマスに戻っても 2 回目は 0）。合計を最大化する。
//   入力:  N T sy sx  /  N 行の数字列（入力が無ければ乱数で N=20, T=120 を作る）
//   出力:  T 文字の移動列（U D L R）
//   実行:  ./a.out greedy | ./a.out beam [幅] | ./a.out chokudai   （既定は beam 幅 300）
//
// ビームサーチの形: 「各深さで、評価の良い上位 W 個の状態だけを残して次の手へ進む」
//   ・候補（親番号・手・評価・ハッシュ）を先に全部作り、上位だけを実際の状態にする（コピーを減らす）
//   ・同じ状態（同じ位置・同じ取得済みマス）はハッシュで 1 つにまとめる（多様性を保つ）
//   ・最後に親をたどって手順を復元する
//
// 作成: 生成AI（Claude）。開催中の AHC で使う場合は、コンテスト開始前に公開済みであることを確認し、
//       提出コードのこの部分に公開URLを書くこと（サイトの「AI利用ルール」ページ参照）。
// 公開URL: https://github.com/cuahohmasin-hash/Kyopro_library_by-siooisi/blob/main/ahc-guide/templates/beam_grid.cpp
#include <bits/stdc++.h>
using namespace std;

namespace param {
constexpr double TIME_LIMIT = 1.80;
constexpr int DEFAULT_WIDTH = 300;
constexpr size_t CHOKUDAI_MAX_NODES = 1500000;  // メモリ対策: これ以上ノードを作らない
}  // namespace param

struct Timer {
    chrono::steady_clock::time_point start = chrono::steady_clock::now();
    double elapsed() const { return chrono::duration<double>(chrono::steady_clock::now() - start).count(); }
};
Timer timer;

struct Rng {
    uint64_t x;
    explicit Rng(uint64_t seed) : x(seed ? seed : 88172645463325252ULL) {}
    uint64_t next() { x ^= x << 13; x ^= x >> 7; x ^= x << 17; return x; }
    int next_int(int n) { return int((unsigned __int128)next() * uint64_t(n) >> 64); }
};

constexpr int MAXN = 30;
int N, T, SY, SX;
int coin[MAXN][MAXN];
uint64_t zobrist[MAXN * MAXN];  // マスごとの乱数（ハッシュ用）
uint64_t zobrist_pos[MAXN * MAXN];
const int DY[4] = {-1, 1, 0, 0}, DX[4] = {0, 0, -1, 1};
const char DC[4] = {'U', 'D', 'L', 'R'};

void read_input() {
    if (!(cin >> N >> T >> SY >> SX)) {
        Rng r(5);
        N = 20, T = 120, SY = 10, SX = 10;
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) coin[y][x] = r.next_int(4) == 0 ? r.next_int(10) : 0;  // 4 マスに 1 つくらい
    } else {
        for (int y = 0; y < N; ++y) {
            string s;
            cin >> s;
            for (int x = 0; x < N; ++x) coin[y][x] = s[x] - '0';
        }
    }
    coin[SY][SX] = 0;  // 出発マスは最初から取得済み扱い
    Rng r(123456789);
    for (int i = 0; i < N * N; ++i) zobrist[i] = r.next(), zobrist_pos[i] = r.next();
}

// [region state]
// 状態: 今の位置・合計・取ったマスの集合・ハッシュ
struct State {
    int y, x, score;
    bitset<MAXN * MAXN> taken;  // 取得済みのマス
    uint64_t hash;              // 取得済みマスの zobrist の xor ＋ 位置の zobrist
};

State initial_state() {
    State s{SY, SX, 0, {}, 0};
    s.taken[SY * N + SX] = 1;
    s.hash = zobrist[SY * N + SX] ^ zobrist_pos[SY * N + SX];
    return s;
}

// 手 d が打てるか（盤面の外に出ないか）
inline bool can_move(const State& s, int d) {
    int ny = s.y + DY[d], nx = s.x + DX[d];
    return 0 <= ny && ny < N && 0 <= nx && nx < N;
}
// 手 d を打ったときの得点の増え方（状態を変えずに計算できる）
inline int gain(const State& s, int d) {
    int ny = s.y + DY[d], nx = s.x + DX[d];
    return s.taken[ny * N + nx] ? 0 : coin[ny][nx];
}
// 手 d を打った後のハッシュ（状態を変えずに計算できる）
inline uint64_t next_hash(const State& s, int d) {
    int c = s.y * N + s.x, nc = (s.y + DY[d]) * N + (s.x + DX[d]);
    uint64_t h = s.hash ^ zobrist_pos[c] ^ zobrist_pos[nc];
    if (!s.taken[nc]) h ^= zobrist[nc];
    return h;
}
void apply_move(State& s, int d) {
    int nc;
    s.score += gain(s, d);
    s.hash = next_hash(s, d);
    s.y += DY[d], s.x += DX[d];
    nc = s.y * N + s.x;
    s.taken[nc] = 1;
}
// [endregion state]

// [region greedy]
// 貪欲: 毎手、隣のマスのうちコインが一番多い方へ（同点なら最初の方向）
string solve_greedy() {
    State s = initial_state();
    string res;
    for (int t = 0; t < T; ++t) {
        int best = -1, best_gain = -1;
        for (int d = 0; d < 4; ++d)
            if (can_move(s, d) && gain(s, d) > best_gain) best_gain = gain(s, d), best = d;
        apply_move(s, best);
        res += DC[best];
    }
    cerr << "greedy score = " << s.score << '\n';
    return res;
}
// [endregion greedy]

// [region evaluate]
// 評価関数: いまの得点だけ。改良するなら「周りに残っているコイン」などを足す（演習）
inline long long evaluate(int score_after_move) { return score_after_move; }
// [endregion evaluate]

// [region beam]
struct Candidate {
    long long eval;
    int parent;  // 前の深さでの状態番号
    int dir;     // 打った手
    uint64_t hash;
};

string solve_beam(int width) {
    vector<State> cur = {initial_state()};
    // 手順の復元用: hist[t][i] = 深さ t+1 の状態 i を作った (親番号, 手)
    vector<vector<pair<int, int>>> hist;
    vector<Candidate> cand;
    unordered_set<uint64_t> seen;
    for (int t = 0; t < T; ++t) {
        // 1) 候補を全部作る（状態はまだコピーしない）
        cand.clear();
        for (int i = 0; i < (int)cur.size(); ++i)
            for (int d = 0; d < 4; ++d)
                if (can_move(cur[i], d))
                    cand.push_back({evaluate(cur[i].score + gain(cur[i], d)), i, d, next_hash(cur[i], d)});
        // 2) 評価の良い順に並べ、同じ状態（同じハッシュ）を除きながら上位 width 個を選ぶ
        //    （全部並べ替えなくても nth_element で上位だけ取り出す方法もある）
        sort(cand.begin(), cand.end(), [](const Candidate& a, const Candidate& b) { return a.eval > b.eval; });
        seen.clear();
        vector<State> next;
        vector<pair<int, int>> h;
        for (const auto& c : cand) {
            if ((int)next.size() >= width) break;
            if (!seen.insert(c.hash).second) continue;  // 重複除去
            State s = cur[c.parent];  // 3) 選ばれた候補だけを実際の状態にする
            apply_move(s, c.dir);
            next.push_back(s);
            h.push_back({c.parent, c.dir});
        }
        cur.swap(next);
        hist.push_back(h);
    }
    // 4) 一番良い最終状態から親をたどって手順を復元
    int best = 0;
    for (int i = 1; i < (int)cur.size(); ++i)
        if (cur[i].score > cur[best].score) best = i;
    cerr << "beam(width=" << width << ") score = " << cur[best].score << ", time = " << timer.elapsed() << '\n';
    string res(T, '?');
    for (int t = T - 1, i = best; t >= 0; --t) {
        res[t] = DC[hist[t][i].second];
        i = hist[t][i].first;
    }
    return res;
}
// [endregion beam]

// [region chokudai]
// chokudaiサーチ: 深さごとに優先度付きキューを持ち、「各深さから 1 個ずつ取り出して展開」を
// 時間いっぱい繰り返す。幅を決めなくてよく、時間に合わせて自然に探索量が決まる。
string solve_chokudai() {
    struct Node {
        State s;
        int parent, dir;
    };
    vector<Node> pool;  // 全ノード（親をたどって復元するので消さない）
    pool.reserve(1 << 20);
    pool.push_back({initial_state(), -1, -1});
    using Item = pair<long long, int>;  // (評価, ノード番号)
    vector<priority_queue<Item>> pq(T + 1);
    vector<unordered_set<uint64_t>> seen(T + 1);
    pq[0].push({0, 0});
    int loops = 0;
    while (timer.elapsed() < param::TIME_LIMIT && pool.size() < param::CHOKUDAI_MAX_NODES) {
        bool any = false;
        for (int t = 0; t < T; ++t) {
            if (pq[t].empty()) continue;
            any = true;
            int id = pq[t].top().second;
            pq[t].pop();
            for (int d = 0; d < 4; ++d) {
                const State& ps = pool[id].s;
                if (!can_move(ps, d)) continue;
                uint64_t h = next_hash(ps, d);
                if (!seen[t + 1].insert(h).second) continue;
                State s = ps;
                apply_move(s, d);
                pool.push_back({s, id, d});
                pq[t + 1].push({evaluate(s.score), (int)pool.size() - 1});
            }
        }
        ++loops;
        if (!any) break;
    }
    int best = pq[T].top().second;
    cerr << "chokudai score = " << pool[best].s.score << ", loops = " << loops << ", nodes = " << pool.size() << '\n';
    string res;
    for (int id = best; pool[id].parent >= 0; id = pool[id].parent) res += DC[pool[id].dir];
    reverse(res.begin(), res.end());
    return res;
}
// [endregion chokudai]

// 出力の検証とスコア計算（自分で作った解が正しいか、必ず別の方法で確かめる）
int simulate(const string& moves) {
    State s = initial_state();
    for (char c : moves) {
        int d = int(find(DC, DC + 4, c) - DC);
        if (d >= 4 || !can_move(s, d)) return -1;
        apply_move(s, d);
    }
    return s.score;
}

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    string mode = argc >= 2 ? argv[1] : "beam";
    int width = argc >= 3 ? atoi(argv[2]) : param::DEFAULT_WIDTH;
    read_input();
    string ans = mode == "greedy" ? solve_greedy() : mode == "chokudai" ? solve_chokudai() : solve_beam(width);
    int sc = simulate(ans);
    if (sc < 0 || (int)ans.size() != T) {
        cerr << "invalid output!\n";
        return 1;
    }
    cout << ans << '\n';
    cerr << "Score = " << sc << '\n';
    return 0;
}
