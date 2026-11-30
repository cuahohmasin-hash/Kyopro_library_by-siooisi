// AHC 道しるべ テンプレ: basic.cpp — AHC の基本骨組み（パラメータ・タイマー・乱数・入出力・ログ）
//
// 例題（説明用の架空の問題）:
//   N 個の正整数 a_i を 2 つのグループに分け、グループの和の差 |S0 - S1| を最小化する。
//   入力:  N  /  a_0 a_1 ... a_{N-1}
//   出力:  各 i のグループ番号 (0 または 1) を空白区切りで 1 行
//
// 流れ: 入力 → 貪欲で初期解 → 時間いっぱい山登り → 出力。標準エラーに Score を出す。
// 自分の問題に使うときに書き換える場所: Input / read_input / Solver の中身 / output
//
// 作成: 生成AI（Claude）。開催中の AHC で使う場合は、コンテスト開始前に公開済みであることを確認し、
//       提出コードのこの部分に公開URLを書くこと（サイトの「AI利用ルール」ページ参照）。
// 公開URL: https://github.com/cuahohmasin-hash/Kyopro_library_by-siooisi/blob/main/ahc-guide/templates/basic.cpp
#include <bits/stdc++.h>
using namespace std;
using ll = long long;

// [region params]
// 調整したい値は 1 か所に集める（あとで変えやすい・実験しやすい）
namespace param {
constexpr double TIME_LIMIT = 1.80;  // 秒。実行時間制限 2 秒なら 1.8〜1.9 秒くらいで止める
constexpr uint64_t SEED = 12345;     // 乱数の種。固定すると毎回同じ結果になり、比較しやすい
}  // namespace param
// [endregion params]

// [region timer]
// 経過時間を測る。steady_clock は時刻合わせの影響を受けない時計
struct Timer {
    chrono::steady_clock::time_point start = chrono::steady_clock::now();
    double elapsed() const {  // 開始からの経過秒
        return chrono::duration<double>(chrono::steady_clock::now() - start).count();
    }
};
// グローバルに置くとプログラム開始と同時に動き出す（入力の読み込み時間も含めて測れる）
Timer timer;
// [endregion timer]

// [region rng]
// xorshift64（Marsaglia）: とても速い乱数。焼きなましなどで何千万回も呼ぶので速さが大事
struct Rng {
    uint64_t x;
    explicit Rng(uint64_t seed) : x(seed ? seed : 88172645463325252ULL) {}
    uint64_t next() {
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        return x;
    }
    // [0, n) の整数（掛け算で範囲に縮める。% より速く偏りも小さい）
    int next_int(int n) { return int((unsigned __int128)next() * uint64_t(n) >> 64); }
    // [lo, hi] の整数
    int next_int(int lo, int hi) { return lo + next_int(hi - lo + 1); }
    // [0, 1) の実数
    double next_double() { return double(next() >> 11) * (1.0 / 9007199254740992.0); }
};
// [endregion rng]

// [region input]
struct Input {
    int n = 0;
    vector<ll> a;
};

Input read_input() {
    Input in;
    cin >> in.n;
    in.a.resize(in.n);
    for (auto& v : in.a) cin >> v;
    return in;
}
// [endregion input]

struct Solver {
    const Input& in;
    Rng rng{param::SEED};
    vector<int> group;  // group[i] = 0 または 1（解そのもの）
    ll sum[2] = {0, 0};  // 各グループの和（差分計算のために持っておく）

    explicit Solver(const Input& in_) : in(in_) {}

    ll cost() const { return llabs(sum[0] - sum[1]); }  // 小さいほど良い

    // [region greedy]
    // 貪欲: 大きい数から順に、いま和が小さい方のグループへ入れる
    void greedy() {
        vector<int> order(in.n);
        iota(order.begin(), order.end(), 0);
        sort(order.begin(), order.end(), [&](int i, int j) { return in.a[i] > in.a[j]; });
        group.assign(in.n, 0);
        for (int i : order) {
            int g = (sum[0] <= sum[1]) ? 0 : 1;
            group[i] = g;
            sum[g] += in.a[i];
        }
    }
    // [endregion greedy]

    // [region climb]
    // 山登り: 「1個を反対へ移す」か「2個を入れ替える」をランダムに試し、悪くならなければ採用
    void hill_climb() {
        ll iter = 0, accepted = 0;
        while (true) {
            // 時計を見るのも時間がかかるので 128 回に 1 回だけ見る
            if ((iter & 127) == 0 && timer.elapsed() > param::TIME_LIMIT) break;
            ++iter;
            if (rng.next_int(2) == 0) {
                // 近傍1: i を反対のグループへ移す
                int i = rng.next_int(in.n);
                int g = group[i];
                ll a = in.a[i];
                ll new_cost = llabs((sum[g] - a) - (sum[1 - g] + a));  // 差分だけで新しいコストが分かる
                if (new_cost <= cost()) {  // 同点も受け入れると、平らな所を動き回れる
                    sum[g] -= a;
                    sum[1 - g] += a;
                    group[i] = 1 - g;
                    ++accepted;
                }
            } else {
                // 近傍2: 違うグループにいる i と j を入れ替える
                int i = rng.next_int(in.n), j = rng.next_int(in.n);
                int gi = group[i], gj = group[j];
                if (gi == gj) continue;
                ll d = in.a[j] - in.a[i];  // グループ gi の和は d だけ増え、gj は d だけ減る
                ll new_cost = llabs((sum[gi] + d) - (sum[gj] - d));
                if (new_cost <= cost()) {
                    sum[gi] += d;
                    sum[gj] -= d;
                    swap(group[i], group[j]);
                    ++accepted;
                }
            }
        }
        cerr << "iterations = " << iter << ", accepted = " << accepted << '\n';
    }
    // [endregion climb]

    void solve() {
        greedy();
        cerr << "greedy cost = " << cost() << '\n';
        hill_climb();
        cerr << "final cost  = " << cost() << '\n';
    }

    // [region output]
    void output() const {
        for (int i = 0; i < in.n; ++i) cout << group[i] << (i + 1 == in.n ? '\n' : ' ');
        // ローカルの集計スクリプトが拾えるように、スコアは標準エラーに決まった形で出す
        cerr << "Score = " << cost() << '\n';
        cerr << "Time = " << timer.elapsed() << '\n';
    }
    // [endregion output]
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    Input in = read_input();
    Solver solver(in);
    solver.solve();
    solver.output();
    return 0;
}
