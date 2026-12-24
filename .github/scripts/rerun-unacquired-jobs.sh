#!/bin/bash

# GitHub のランナーが割り当てられず、始まらないままキャンセルされたジョブを再実行する。
# macOS のランナーが混み合うと、15 分ほど待った後に GitHub がジョブをキャンセルし、実行全体が失敗になる。
# コードの問題ではなく、時間を置いて再実行すれば通ることが多い。
# - 開いている PR と既定のブランチの、最新のコミットの実行だけを対象にする。
#   同じブランチの同じコミットの実行が複数あるときは (PR を開き直したときなど)、最も新しいものだけを見る
# - ほかの理由で失敗したジョブが 1 つでもある実行には触れない (コードの問題による失敗を残す)
# - 作成から 24 時間を過ぎた実行には触れない。混み合う時間帯は夜に偏るので、回数ではなく、
#   空いている時間帯を必ず含む長さで打ち切る
#
# 使い方: rerun-unacquired-jobs.sh [--dry-run]
#   --dry-run を付けると、再実行せずに再実行する対象を表示するだけにする。
#   対象のリポジトリは gh の規則で決まる (GH_REPO 環境変数、またはカレントディレクトリのリポジトリ)。

set -euo pipefail

# 引数を書き間違えたときに本当に再実行してしまわないよう、知らない引数ではエラーにする
dry_run=false
case "${1:-}" in
    --dry-run) dry_run=true ;;
    "") ;;
    *)
        echo "Usage: $0 [--dry-run]" >&2
        exit 2
        ;;
esac

# macOS のジョブを含むワークフロー
workflows=(
    pull-request-status-check.yml
    create-cache-for-ccache.yml
)

declare -A current_shas=()
declare -A seen=()
status=0

# 実行の失敗が、ランナーが割り当てられなかったことだけによるものかを調べる。
# 一部のジョブだけを再実行すると、残りのジョブは新しい ID で次の試行に写されるが、注釈は写されない。
# 写されたジョブは完了の時刻が元のままで、作成の時刻より前になる。これで見分けて、元のジョブの注釈を見る
failed_only_by_unacquired_jobs() {
    local run_id=$1 latest_attempt failed_jobs attempt job_id conclusion steps completed_at origin name job hits
    local -A annotated_ids=()
    local -a unstarted_jobs=()
    # 一覧を取った後に人が再実行していることもあるので、試行の番号は一覧のものを使わずに取り直す
    latest_attempt=$(gh api "repos/{owner}/{repo}/actions/runs/$run_id" --jq .run_attempt) || return 2
    # 一覧は件数に応じて遅くなり、70 件ほどで API が時間切れ (HTTP 502) になるので、少しずつ取る
    # ジョブの名前は PR の側で自由に決められるので、ログに出したときにランナーへのコマンド (##[...]) と
    # 解釈されないよう、角括弧を置き換える (行頭の :: も解釈されるので、名前は行の途中に出す)
    failed_jobs=$(gh api "repos/{owner}/{repo}/actions/runs/$run_id/jobs?filter=all&per_page=30" --paginate \
        --jq '.jobs[] | select(.conclusion != "success" and .conclusion != "skipped")
            | [.run_attempt, .id, (.conclusion // .status), (.steps | length), (.completed_at // "-"),
               (if .completed_at and .completed_at < .created_at then "copied" else "original" end),
               (.name | gsub("\\["; "("))]
            | @tsv') || return 2

    while IFS=$'\t' read -r attempt job_id conclusion steps completed_at origin name; do
        job="$completed_at $name"
        if [ "$origin" = original ] || [ -z "${annotated_ids["$job"]:-}" ]; then
            annotated_ids["$job"]=$job_id
        fi
        [ "$attempt" = "$latest_attempt" ] || continue
        if [ "$conclusion" != cancelled ] || [ "$steps" -ne 0 ]; then
            echo "  - $name: $conclusion"
            return 1
        fi
        unstarted_jobs+=("$job")
    done <<<"$failed_jobs"
    [ ${#unstarted_jobs[@]} -gt 0 ] || return 1

    # 人がキャンセルしたジョブも始まっていなければ同じ形になるので、注釈で見分ける。
    # ジョブの ID は、注釈の付いているチェックの ID と同じである
    for job in "${unstarted_jobs[@]}"; do
        name=${job#* }
        hits=$(gh api "repos/{owner}/{repo}/check-runs/${annotated_ids["$job"]}/annotations" \
            --jq '[.[] | select(.message | contains("was not acquired by Runner"))] | length') || return 2
        if [ "$hits" -eq 0 ]; then
            echo "  - $name: cancelled"
            return 1
        fi
        echo "  - $name: no runner"
    done
}

rerun_failed_jobs() {
    local run_id=$1
    echo "  rerun"
    if ! $dry_run; then
        # 残りの実行も調べるので、失敗しても続ける。権限の不足などに気付けるよう、最後にエラーで終わる
        if ! gh run rerun "$run_id" --failed; then
            echo "::warning::Failed to rerun $run_id"
            status=1
        fi
    fi
}

# 取得に失敗したときはエラーで止まるよう、ループに渡す前に変数に受ける
since=$(date -u -d '24 hours ago' +%Y-%m-%dT%H:%M:%SZ)
pr_shas=$(gh pr list --state open --limit 1000 --json headRefOid --jq '.[].headRefOid')
default_branch_sha=$(gh api 'repos/{owner}/{repo}/commits/HEAD' --jq .sha)
for sha in $pr_shas $default_branch_sha; do
    current_shas[$sha]=1
done

for workflow in "${workflows[@]}"; do
    # 新しいものから順に返る
    runs=$(gh api -X GET "repos/{owner}/{repo}/actions/workflows/$workflow/runs" --paginate \
        -f created=">=$since" -f per_page=100 \
        --jq '.workflow_runs[] | [.id, .head_sha, (.conclusion // .status), .run_attempt, .head_branch] | @tsv')

    # ループの中の gh が一覧を読んでしまわないよう、標準入力とは別の番号で渡す
    while IFS=$'\t' read -r -u 3 run_id sha run_conclusion attempt branch; do
        # 一覧が空のときも空の行が 1 行渡される
        [ -n "$run_id" ] || continue
        # 別のブランチの手動実行が同じコミットの既定のブランチの実行を隠さないよう、ブランチも合わせて見分ける
        [ -z "${seen["$workflow $sha $branch"]:-}" ] || continue
        seen["$workflow $sha $branch"]=1

        # 一部のジョブだけを再実行して成功し、キャンセルされたジョブが残った実行は、failure ではなく cancelled になる
        case $run_conclusion in
            failure | cancelled) ;;
            *) continue ;;
        esac

        echo "$workflow $run_id ($branch, attempt $attempt, $run_conclusion)"
        if [ -z "${current_shas[$sha]:-}" ]; then
            echo "  skip: not the latest commit"
            continue
        fi

        result=0
        failed_only_by_unacquired_jobs "$run_id" || result=$?
        case $result in
            0) rerun_failed_jobs "$run_id" ;;
            1) echo "  skip: failed for another reason" ;;
            *)
                echo "::warning::Failed to inspect $run_id"
                status=1
                ;;
        esac
    done 3<<<"$runs"
done

exit $status
