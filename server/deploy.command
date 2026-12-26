#!/bin/bash
# Puts the game and the turn server on your Cloudflare account. Safe to run again after any change.
set -e; cd "$(dirname "$0")"; npx --yes wrangler@4 whoami | grep -q "not authenticated" && npx --yes wrangler@4 login
npx --yes wrangler@4 deploy
if ! npx --yes wrangler@4 secret list | grep -q CREW_CODE; then echo; echo "Pick a crew code. Friends type it once when they make a login."; npx --yes wrangler@4 secret put CREW_CODE; fi
