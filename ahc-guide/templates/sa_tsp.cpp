// AHC 道しるべ テンプレ: sa_tsp.cpp — 巡回セールスマン問題（TSP）で学ぶ 貪欲 → 山登り → 焼きなまし
//
// 例題: 平面上の N 点をすべて 1 回ずつ訪れて元に戻る巡回路の長さを最小化する。
//   入力:  N  /  x_0 y_0  /  ...  /  x_{N-1} y_{N-1}   （入力が無ければ乱数で N=200 点を作る）
//   出力:  訪れる順番（0..N-1 の並べ替え）を 1 行
//   実行:  ./a.out < in.txt            焼きなまし（既定）
//          ./a.out hc < in.txt         山登り（悪くなる変更は受け入れない）
//          ./a.out greedy < in.txt     最近傍法の貪欲だけ
// 近傍は 2-opt（巡回路の一部を反転する）。差分計算で長さの変化を O(1) で求める。
//
// 作成: 生成AI（Claude）。開催中の AHC で使う場合は、コンテスト開始前に公開済みであることを確認し、
//       提出コードのこの部分に公開URLを書くこと（サイトの「AI利用ルール」ページ参照）。
// 公開URL: https://github.com/cuahohmasin-hash/Kyopro_library_by-siooisi/blob/main/ahc-guide/templates/sa_tsp.cpp
#include <bits/stdc++.h>
using namespace std;

// [region params]
namespace param {
constexpr double TIME_LIMIT = 1.80;  // 秒
constexpr double T_START = 30.0;     // 開始温度: 序盤に受け入れたい「悪化量」くらい
constexpr double T_END = 0.3;        // 終了温度: ほぼ山登りになるくらい小さく
constexpr uint64_t SEED = 1;
}  // namespace param
// [endregion params]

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

// [region input]
int N;
vector<double> X, Y;
vector<double> D;  // D[i * N + j] = 点 i と点 j の距離（前計算しておく）
inline double dist(int i, int j) { return D[i * N + j]; }

void read_input() {
    if (!(cin >> N)) {  // 入力が無ければ乱数で作る（手元の動作確認用）
        Rng r(2024);
        N = 200;
        X.resize(N), Y.resize(N);
        for (int i = 0; i < N; ++i) X[i] = r.next_int(1001), Y[i] = r.next_int(1001);
    } else {
        X.resize(N), Y.resize(N);
        for (int i = 0; i < N; ++i) cin >> X[i] >> Y[i];
    }
    D.assign(N * N, 0.0);
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j) D[i * N + j] = hypot(X[i] - X[j], Y[i] - Y[j]);
}
// [endregion input]

double tour_length(const vector<int>& t) {
    double s = 0;
    for (int i = 0; i < N; ++i) s += dist(t[i], t[(i + 1) % N]);
    return s;
}

// [region greedy]
// 最近傍法: 今いる点から、まだ訪れていない一番近い点へ進むことを繰り返す
vector<int> nearest_neighbor() {
    vector<int> t = {0};
    vector<bool> used(N, false);
    used[0] = true;
    for (int k = 1; k < N; ++k) {
        int cur = t.back(), best = -1;
        for (int j = 0; j < N; ++j)
            if (!used[j] && (best < 0 || dist(cur, j) < dist(cur, best))) best = j;
        used[best] = true;
        t.push_back(best);
    }
    return t;
}
// [endregion greedy]

// [region delta]
// 2-opt: 位置 i と i+1 の間、j と j+1 の間の 2 本の辺を切り、
//        区間 [i+1, j] を反転してつなぎ直す。変わるのは辺 2 本だけなので O(1) で差分が出る。
//   変更前: a-b ... c-d    変更後: a-c ... b-d
double two_opt_delta(const vector<int>& t, int i, int j) {
    int a = t[i], b = t[i + 1], c = t[j], d = t[(j + 1) % N];
    return dist(a, c) + dist(b, d) - dist(a, b) - dist(c, d);
}
// [endregion delta]

// [region loop]
// mode = 0: 焼きなまし, 1: 山登り
vector<int> anneal(vector<int> t, int mode) {
    Rng rng(param::SEED);
    double cur = tour_length(t);
    vector<int> best = t;
    double best_len = cur;
    double temp = param::T_START;
    long long iter = 0, accepted = 0;
    while (true) {
        if ((iter & 255) == 0) {  // 256 回に 1 回だけ時計を見て温度を更新
            double progress = timer.elapsed() / param::TIME_LIMIT;  // 0 → 1
            if (progress >= 1.0) break;
            // 温度は開始温度から終了温度へ「指数的に」下げる
            temp = param::T_START * pow(param::T_END / param::T_START, progress);
        }
        ++iter;
        int i = rng.next_int(N), j = rng.next_int(N);
        if (i > j) swap(i, j);
        if (j - i < 2 || (i == 0 && j == N - 1)) continue;  // 変化しない組は飛ばす
        double delta = two_opt_delta(t, i, j);  // 負なら短くなる（良くなる）
        // [region accept]
        bool ok;
        if (delta <= 0) ok = true;                     // 良くなる・同じなら必ず採用
        else if (mode == 1) ok = false;                // 山登りは悪化を受け入れない
        else ok = rng.next_double() < exp(-delta / temp);  // 焼きなまし: 悪化量と温度で確率的に採用
        // [endregion accept]
        if (!ok) continue;
        reverse(t.begin() + i + 1, t.begin() + j + 1);  // 採用したら実際に反転
        cur += delta;
        ++accepted;
        if (cur < best_len - 1e-9) best_len = cur, best = t;  // 最良解は別に保存しておく
    }
    cerr << "iterations = " << iter << ", accepted = " << accepted << '\n';
    return best;
}
// [endregion loop]

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    string mode = argc >= 2 ? argv[1] : "sa";
    read_input();
    vector<int> t = nearest_neighbor();
    cerr << "greedy length = " << tour_length(t) << '\n';
    if (mode != "greedy") t = anneal(t, mode == "hc" ? 1 : 0);
    double len = tour_length(t);
    cerr << "mode = " << mode << ", final length = " << len << '\n';
    for (int i = 0; i < N; ++i) cout << t[i] << (i + 1 == N ? '\n' : ' ');
    cerr << "Score = " << llround(len) << '\n';
    return 0;
}
