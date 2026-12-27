#!/bin/sh
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# Fetches the sources of all baselines at the versions of the paper.
cd "$(dirname "$0")" || exit 1
rc=0
sh hpfft/fetch.sh || rc=1
sh flexllm/fetch.sh || rc=1
sh streamntt/fetch.sh || rc=1
sh spiral/fetch.sh all || rc=1
[ $rc = 0 ] || echo "some sources are missing, see the messages above" >&2
exit $rc
