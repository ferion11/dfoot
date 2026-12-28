#!/bin/sh
# Writes version.h: dfoot's own version, for --version, and the version of
# the foot release it is based on, for XTVERSION and secondary DA.

set -e

if [ ${#} -ne 4 ]; then
    echo "Usage: ${0} <dfoot_version> <foot_version> <src_dir> <out_file>"
    exit 1
fi

default_version=${1}
foot_version=${2}
src_dir=${3}
out_file=${4}

if [ -e "${src_dir}/.git" ] && command -v git > /dev/null &&
       commit=$(git -C "${src_dir}" rev-parse --short HEAD 2> /dev/null); then
    # dfoot's tags are vX.Y.Z; the numeric ones (1.29.0) are foot's
    if tag=$(git -C "${src_dir}" describe --tags --exact-match --match 'v[0-9]*' 2> /dev/null); then
        git_version=${tag#v}
    else
        git_version="${default_version}-g${commit}"
    fi

    git_branch=$(git -C "${src_dir}" rev-parse --abbrev-ref HEAD)
    new_version="${git_version} ($(date "+%b %d %Y"), branch '${git_branch}')"
else
    new_version="${default_version}"
fi

IFS=. read -r major minor patch <<EOF
${foot_version}
EOF

new_version="#define DFOOT_VERSION \"${new_version}\"
#define FOOT_VERSION \"${foot_version}\"
#define FOOT_MAJOR ${major}
#define FOOT_MINOR ${minor}
#define FOOT_PATCH ${patch}
#define FOOT_EXTRA \"\""

if [ -f "${out_file}" ]; then
    old_version=$(cat "${out_file}")
else
    old_version=""
fi

if [ "${old_version}" != "${new_version}" ]; then
    echo "${new_version}" > "${out_file}"
fi
