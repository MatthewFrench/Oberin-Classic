#!/usr/bin/env python3
"""Exercise party membership and two crafting recipes in a disposable world."""
import json
from pathlib import Path
import tempfile
import time

from run_session import Session, arguments, require

CRAFTER = 'Macfern'


def supply_materials(world):
    # The player is still offline. Recipe outcomes use the ordinary game rolls.
    path = world / 'Accounts' / CRAFTER
    account = json.loads(path.read_text())
    for item, count in ((258, 10), (292, 10), (145, 1)):  # logs, cloth, shears
        slot = next(s for s in account['inventory'][1:] if s['itemId'] == 0)
        slot.update(itemId=item, count=count)
    account['skills']['Woodworking'] = 6400
    account['skills']['Tailoring'] = 6400
    path.write_text(json.dumps(account))


def check_party(session):
    session.send(CRAFTER, 'party_add')
    session.wait(lambda: 'Winoak' in session.states[CRAFTER]['party'] and
                 'winoak' in session.players[CRAFTER]['party'], 'adding Winoak')
    session.send(CRAFTER, 'party_remove')
    session.wait(lambda: not session.states[CRAFTER]['party'] and
                 not session.players[CRAFTER]['party'], 'removing Winoak')


def craft(session, item, material, quantity):
    def inventory():
        return session.players[CRAFTER]['items']

    before = inventory().get(str(item), 0)
    available = inventory()[str(material)]
    for attempt in range(1, 6):
        time.sleep(0.8)  # Respect the normal action cooldown.
        session.send(CRAFTER, 'craft', item=item)
        session.wait(lambda: inventory()[str(material)] == available - attempt and
                     inventory() == session.states[CRAFTER]['items'], 'ingredient consumption', 20)
        made = inventory().get(str(item), 0) - before
        if made:
            require(made == quantity, 'unexpected recipe yield')
            return {'item': item, 'material': material, 'consumed': attempt, 'produced': made}
    raise RuntimeError('No crafting success in five attempts')


def main():
    args = arguments()
    with tempfile.TemporaryDirectory(prefix='oberin-multiplayer-') as root:
        session = Session(args, Path(root).resolve())
        try:
            session.boot(prepare_world=supply_materials)
            check_party(session)
            kindling = craft(session, 373, 258, 1)
            bandages = craft(session, 259, 292, 10)
            final = session.players[CRAFTER]['items']
        finally:
            session.close()
        account = json.loads((session.world / 'Accounts' / CRAFTER).read_text())
        saved = {str(slot['itemId']): slot['count'] for slot in account['inventory'][1:] if slot['itemId']}
        require(saved == final, 'crafted inventory did not persist after logout')
        if args.report:
            results = dict(passed=True, classes=session.classes, party_add_remove=True, saved=True,
                           crafts=[kindling, bandages], events=session.events)
            args.report.write_text(json.dumps(results, indent=2) + '\n', encoding='utf-8')
        print('Party add/remove and saved kindling and bandages verified')


if __name__ == '__main__':
    main()
