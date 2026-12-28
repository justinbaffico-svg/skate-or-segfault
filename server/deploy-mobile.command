#!/bin/bash
# Puts the phone version on its own address. Deploy the main game first: this one uses its turn server. Safe to run again after any change.
set -e; cd "$(dirname "$0")/mobile"; npx --yes wrangler@4 whoami | grep -q "not authenticated" && npx --yes wrangler@4 login
npx --yes wrangler@4 deploy
