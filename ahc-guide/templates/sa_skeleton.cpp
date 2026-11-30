// AHC 道しるべ テンプレ: sa_skeleton.cpp — 書き換えて使う焼きなましの骨組み（複数の近傍・差分計算・巻き戻し）
//
// 例題（説明用の架空の問題）:
//   重さ w_i の荷物 N 個を K 台のトラックに分ける。各トラックの積載量 L_k がなるべく均等になるように、
//   「平均からのずれの二乗和」 sum_k (L_k - 平均)^2 を最小化する。
//   入力:  N K  /  w_0 ... w_{N-1}
//   出力:  各荷物のトラック番号を空白区切り
//
// 自分の問題に使うときに書き換える場所（★印）:
//   ★ State: 解を表す変数と、差分計算に必要な集計値（ここでは各トラックの積載量）
//   ★ Move / propose: 近傍（小さな変更）の種類と、そのランダムな作り方
//   ★ delta: 変更したら評価値がいくつ変わるか（適用せずに計算できると速い）
//   ★ apply / undo: 変更の適用と取り消し
// ループ本体（anneal）は問題によらずほぼそのまま使える。
//
// 作成: 生成AI（Claude）。開催中の AHC で使う場合は、コンテスト開始前に公開済みであることを確認し、
//       提出コードのこの部分に公開URLを書くこと（サイトの「AI利用ルール」ページ参照）。
// 公開URL: https://github.com/cuahohmasin-hash/Kyopro_library_by-siooisi/blob/main/ahc-guide/templates/sa_skeleton.cpp
#include <bits/stdc++.h>
using namespace std;
using ll = long long;

namespace param {
constexpr double TIME_LIMIT = 1.80;
constexpr double MOVE_RATIO = 0.5;  // 近傍の選び方: この確率で「移動」、残りで「交換」
constexpr double START_QUANTILE = 0.25;  // 開始温度 = 悪化量の下位 25% の値（estimate_start_temp 参照）
constexpr double T_END_RATIO = 1e-8;     // 終了温度 = 開始温度 × これ
constexpr uint64_t SEED = 1;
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
    double next_double() { return double(next() >> 11) * (1.0 / 9007199254740992.0); }
};

int N, K;
vector<ll> W;

// [region state]
// ★ 解と、差分計算のための集計値をまとめて持つ
struct State {
    vector<int> bin;  // bin[i] = 荷物 i を積むトラック
    vector<ll> load;  // load[k] = トラック k の積載量（bin から計算できるが、毎回数えると遅いので持つ）
    ll cost = 0;      // 評価値 = sum_k load[k]^2（合計は一定なので、ずれの二乗和の最小化と同じ）

    void init_greedy() {  // 初期解: 重い順に、いま一番軽いトラックへ
        vector<int> order(N);
        iota(order.begin(), order.end(), 0);
        sort(order.begin(), order.end(), [](int a, int b) { return W[a] > W[b]; });
        bin.assign(N, 0);
        load.assign(K, 0);
        for (int i : order) {
            int k = int(min_element(load.begin(), load.end()) - load.begin());
            bin[i] = k;
            load[k] += W[i];
        }
        cost = 0;
        for (ll l : load) cost += l * l;
    }
};
// [endregion state]

// [region move]
// ★ 近傍の種類。ここでは 2 種類: 1 個を別のトラックへ移す / 違うトラックの 2 個を交換する
struct Move {
    enum Type { RELOCATE, SWAP } type;
    int i = -1, j = -1;   // 対象の荷物
    int from = -1, to = -1;  // RELOCATE 用: 移動元と移動先
};

// ランダムに近傍を 1 つ作る。意味のない変更（同じトラックへの移動など）は作らない
bool propose(const State& s, Rng& rng, Move& m) {
    if (rng.next_double() < param::MOVE_RATIO) {
        m.type = Move::RELOCATE;
        m.i = rng.next_int(N);
        m.from = s.bin[m.i];
        m.to = rng.next_int(K - 1);
        if (m.to >= m.from) ++m.to;  // from 以外から一様に選ぶ小技
        return true;
    }
    m.type = Move::SWAP;
    m.i = rng.next_int(N);
    m.j = rng.next_int(N);
    return s.bin[m.i] != s.bin[m.j] && W[m.i] != W[m.j];
}
// [endregion move]

// [region delta]
// ★ 適用せずに評価値の変化量を計算する（変わるのはトラック 2 台分だけ → O(1)）
ll delta(const State& s, const Move& m) {
    if (m.type == Move::RELOCATE) {
        ll w = W[m.i], a = s.load[m.from], b = s.load[m.to];
        // (a-w)^2 + (b+w)^2 - a^2 - b^2
        return 2 * w * (b - a + w);
    }
    int ka = s.bin[m.i], kb = s.bin[m.j];
    ll d = W[m.j] - W[m.i];  // トラック ka は d 増え、kb は d 減る
    ll a = s.load[ka], b = s.load[kb];
    // (a+d)^2 + (b-d)^2 - a^2 - b^2
    return 2 * d * (a - b + d);
}
// [endregion delta]

// [region apply]
// ★ 変更の適用と取り消し。delta を適用せずに計算できない問題では、
//    「apply → 評価値を計算 → 不採用なら undo」という使い方をする（巻き戻し方式）。
void apply(State& s, const Move& m, ll d) {
    if (m.type == Move::RELOCATE) {
        s.load[m.from] -= W[m.i];
        s.load[m.to] += W[m.i];
        s.bin[m.i] = m.to;
    } else {
        int ka = s.bin[m.i], kb = s.bin[m.j];
        ll diff = W[m.j] - W[m.i];
        s.load[ka] += diff;
        s.load[kb] -= diff;
        swap(s.bin[m.i], s.bin[m.j]);
    }
    s.cost += d;
}
void undo(State& s, const Move& m, ll d) {
    if (m.type == Move::RELOCATE) {
        Move back = m;
        swap(back.from, back.to);
        apply(s, back, -d);
    } else {
        apply(s, m, -d);  // 交換はもう一度同じ交換をすれば元に戻る
    }
}
// [endregion apply]

// [region temperature]
// 開始温度の目安を自動で測る: ランダムな近傍を 1000 個作り、「悪化量」の小さい方から
// START_QUANTILE の位置の値を使う。平均を使うと、たまにある巨大な悪化に引っ張られて熱すぎる。
double estimate_start_temp(const State& s, Rng& rng) {
    vector<double> worse;
    for (int t = 0; t < 1000; ++t) {
        Move m;
        if (!propose(s, rng, m)) continue;
        ll d = delta(s, m);
        if (d > 0) worse.push_back(double(d));
    }
    if (worse.empty()) return 1.0;
    sort(worse.begin(), worse.end());
    return worse[size_t(param::START_QUANTILE * double(worse.size() - 1))];
}
// [endregion temperature]

// [region loop]
// 焼きなましの本体（問題によらずほぼ共通）
State anneal(State s) {
    Rng rng(param::SEED);
    const double t_start = estimate_start_temp(s, rng);
    const double t_end = t_start * param::T_END_RATIO;
    State best = s;
    double temp = t_start;
    const double t0 = timer.elapsed();
    ll iter = 0, accepted = 0;
    while (true) {
        if ((iter & 255) == 0) {
            double progress = (timer.elapsed() - t0) / (param::TIME_LIMIT - t0);
            if (progress >= 1.0) break;
            temp = t_start * pow(t_end / t_start, progress);
        }
        ++iter;
        Move m;
        if (!propose(s, rng, m)) continue;
        ll d = delta(s, m);
        // 最小化なので d <= 0 なら改善。悪化なら確率 exp(-d / temp) で受け入れる
        if (d <= 0 || rng.next_double() < exp(-double(d) / temp)) {
            apply(s, m, d);
            ++accepted;
            if (s.cost < best.cost) best = s;  // 状態が大きい問題では、コピーの代わりに更新回数を減らす工夫をする
        }
    }
    cerr << "start temp = " << t_start << ", iterations = " << iter << ", accepted = " << accepted << '\n';
    return best;
}
// [endregion loop]

double spread_score(const State& s) {  // 表示用: 平均からのずれの二乗和
    double avg = 0;
    for (ll l : s.load) avg += double(l);
    avg /= K;
    double r = 0;
    for (ll l : s.load) r += (double(l) - avg) * (double(l) - avg);
    return r;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    if (!(cin >> N >> K)) {  // 入力が無ければ乱数で作る
        Rng r(7);
        N = 200, K = 10;
        W.resize(N);
        for (auto& w : W) w = 1 + r.next_int(1000000);
    } else {
        W.resize(N);
        for (auto& w : W) cin >> w;
    }
    State s;
    s.init_greedy();
    cerr << "greedy: max-min = " << *max_element(s.load.begin(), s.load.end()) - *min_element(s.load.begin(), s.load.end()) << '\n';
    // 巻き戻しの確認（デバッグの基本）: ランダムな変更を apply → undo して元に戻るか
    {
        Rng r(99);
        State copy = s;
        for (int t = 0; t < 1000; ++t) {
            Move m;
            if (!propose(s, r, m)) continue;
            ll d = delta(s, m);
            apply(s, m, d);
            undo(s, m, d);
        }
        assert(copy.bin == s.bin && copy.load == s.load && copy.cost == s.cost);
    }
    State best = anneal(s);
    cerr << "final:  max-min = " << *max_element(best.load.begin(), best.load.end()) - *min_element(best.load.begin(), best.load.end()) << '\n';
    for (int i = 0; i < N; ++i) cout << best.bin[i] << (i + 1 == N ? '\n' : ' ');
    cerr << "Score = " << llround(spread_score(best)) << '\n';
    return 0;
}
