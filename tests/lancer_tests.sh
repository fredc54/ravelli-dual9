#!/bin/sh
# Compile et lance les tests sur PC (aucun matériel, aucun Arduino) : g++ suffit.
cd "$(dirname "$0")" || exit 1
FW=../firmware/ravelli-dual9
set -e
FWD=../firmware/ravelli-dual9
[ -f $FWD/identifiants.h ] || { cp $FWD/identifiants.exemple.h $FWD/identifiants.h; CREE=1; }
trap '[ -z "$CREE" ] || rm -f $FWD/identifiants.h' EXIT
echo "== protocole + maître du bus (poêle simulé)"
g++ -std=gnu++17 -Wall -I$FW -Istubs test_protocole_maitre.cpp -o /tmp/test_protocole_maitre && /tmp/test_protocole_maitre
echo "== application complète (entités HA, configuration, pages)"
g++ -std=gnu++17 -Wall -I$FW -Istubs test_application.cpp stubs/stubs_impl.cpp -o /tmp/test_application && /tmp/test_application
