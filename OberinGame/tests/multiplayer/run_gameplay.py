#!/usr/bin/env python3
"""Exercise merchant, bank, ground inventory, food and potions through three clients."""
import json
from pathlib import Path
import tempfile
import time

from run_session import ROLES, SERVER, Session, arguments, create_account, require


class GameplaySession(Session):
    def boot(self):
        self.start(SERVER)
        self.wait(lambda: bool(self.states.get(SERVER, {}).get('destinations')),
                  'server world destinations', 45)
        endpoint = create_account.parse_endpoint(f'http://127.0.0.1:{self.http_port}')
        destinations = self.states[SERVER]['destinations']
        def closest(kind):
            choices = [p for p in destinations if p['kind'] == kind]
            require(bool(choices), f'no {kind} in the shipped world')
            return min(choices, key=lambda p: abs(p['left'] - 1932) + abs(p['top'] - 1715))
        self.locations = {'Macfern': closest('bread_shop'), 'Winoak': closest('bank')}
        for name, job in self.classes.items():
            payload = create_account.build_payload(name, 'Male', self.passwords[name],
                                                   name + '@example.com', job)
            create_account.request(endpoint, 'PUT', '/create', payload)
            path = self.world / 'Accounts' / name
            account = json.loads(path.read_text())
            # Only offline disposable fixtures are adjusted. All measured actions
            # below pass through the normal client protocol and server handlers.
            if name in self.locations:
                location = self.locations[name]
                account['position']['row'] = (location['left'] + location['right']) // 2
                account['position']['col'] = (location['top'] + location['bottom']) // 2
            account['inventory'][0] = {'itemId': 3, 'count': 232}
            if not any(slot['itemId'] == 283 for slot in account['inventory'][1:]):
                empty = next(slot for slot in account['inventory'][1:] if slot['itemId'] == 0)
                empty.update(itemId=283, count=5)
            account['stats']['hunger'] = 2000
            account['stats']['hitPoints'] = account['stats']['strength'] - 15
            account['stats']['magicPoints'] = account['stats']['intelligence'] - 15
            path.write_text(json.dumps(account))
        for name in ROLES:
            self.start(name)
        self.wait(lambda: set(self.players) == set(ROLES) and all(
            self.states.get(n, {}).get('world_ready') and self.states[n].get('items', {}).get('256') == 20
            for n in ROLES), 'three player inventories', 60)
        require(self.players['Winoak']['shop'] == 9999, 'bank fixture must be inside the real bank')
        require(self.players['Macfern']['shop'] == self.locations['Macfern']['shop'],
                'merchant fixture must be inside the real shop')


def counts(session, name, item):
    return (session.players[name]['items'].get(str(item), 0),
            session.states[name]['items'].get(str(item), 0))


def wait_count(session, name, item, expected):
    session.wait(lambda: counts(session, name, item) == (expected, expected),
                 f'{name} item {item} expected {expected} on server and client')


def check_ground(session, results):
    name, item = 'Linpine', 301
    baseline = counts(session, name, item)[0]
    session.send(name, 'drop', item=item, count=3)
    wait_count(session, name, item, baseline - 3)
    session.send(name, 'inspect', what='ground')
    session.wait(lambda: session.states[name]['ground'].get(str(item)) == 3, 'three coal on ground')
    session.send(name, 'take', item=item, count=2)
    wait_count(session, name, item, baseline - 1)
    session.send(name, 'inspect', what='ground')
    session.wait(lambda: session.states[name]['ground'].get(str(item)) == 1, 'one coal remains')
    session.send(name, 'take', item=item, count=1)
    wait_count(session, name, item, baseline)
    results['ground'] = dict(player=name, item=item, dropped=3, picked_up=[2, 1], final=baseline)
    print('Drop and two partial pickups preserved the inventory total', flush=True)


def check_bank(session, results):
    name, item = 'Winoak', 301
    baseline = counts(session, name, item)[0]
    session.send(name, 'drop', item=item, count=3)
    wait_count(session, name, item, baseline - 3)
    session.send(name, 'inspect', what='bank')
    session.wait(lambda: session.players[name]['bank'].get(str(item)) ==
                 session.states[name]['bank'].get(str(item)) == 3, 'three coal in bank')
    session.send(name, 'withdraw', item=item, count=2)
    wait_count(session, name, item, baseline - 1)
    session.send(name, 'inspect', what='bank')
    session.wait(lambda: session.players[name]['bank'].get(str(item)) ==
                 session.states[name]['bank'].get(str(item)) == 1, 'one coal remains banked')
    session.send(name, 'drop', item=297, count=2)
    session.send(name, 'inspect', what='bank')
    session.wait(lambda: session.players[name]['bank'].get('297') ==
                 session.states[name]['bank'].get('297') == 2, 'amber deposit')
    start_gold = session.players[name]['gold']
    session.send(name, 'deposit_gold', count=100)
    session.send(name, 'inspect', what='bank')
    session.wait(lambda: session.players[name]['gold'] == session.states[name]['gold'] == start_gold - 100
                 and session.players[name]['bank_gold'] == session.states[name]['bank_gold'] == 100,
                 'deposit gold balance')
    session.send(name, 'withdraw_gold', count=30)
    session.send(name, 'inspect', what='bank')
    session.wait(lambda: session.players[name]['gold'] == session.states[name]['gold'] == start_gold - 70
                 and session.players[name]['bank_gold'] == session.states[name]['bank_gold'] == 70,
                 'withdraw gold balance')
    results['bank'] = dict(player=name, deposited={str(item): 3, '297': 2}, withdrawn={str(item): 2},
                           final=session.players[name]['bank'], gold_deposited=100, gold_withdrawn=30, gold_remaining=70)
    print('Bank deposits and partial withdrawal replicated correctly', flush=True)


def check_merchant(session, results):
    name, item = 'Macfern', 256
    baseline = counts(session, name, item)[0]
    gold = session.players[name]['gold']
    session.send(name, 'inspect', what='shop')
    session.wait(lambda: str(item) in session.states[name]['shop'], 'merchant bread stock')
    price = session.states[name]['shop'][str(item)]['cost']
    session.send(name, 'buy', item=item, count=2)
    wait_count(session, name, item, baseline + 2)
    session.wait(lambda: session.players[name]['gold'] == session.states[name]['gold'] == gold - 2 * price,
                 'purchase gold balance')
    session.send(name, 'inspect', what='sell')
    time.sleep(0.7)
    session.send(name, 'sell', item=item, count=1)
    wait_count(session, name, item, baseline + 1)
    sell_price = max(price // 2, 1)
    session.wait(lambda: session.players[name]['gold'] == session.states[name]['gold'] == gold - 2 * price + sell_price,
                 'sale gold balance')
    results['merchant'] = dict(player=name, item=item, bought=2, sold=1, buy_price=price,
                               sell_price=sell_price, gold_before=gold, gold_after=session.players[name]['gold'])
    print('Merchant purchase and sale balanced goods and gold', flush=True)


def check_consumables(session, results):
    results['consumables'] = []
    for name in ROLES:
        bottles_before = counts(session, name, 257)[0]
        for item, stat in ((256, 'hunger'), (282, 'hp'), (283, 'mp')):
            time.sleep(0.8)
            session.poll()
            count = counts(session, name, item)[0]
            before = session.players[name][stat]
            require(count > 0, f'{name} has no consumable {item}')
            if stat != 'hunger':
                require(before < session.players[name]['max' if stat == 'hp' else 'max_mp'],
                        f'{name} must need the potion effect')
            session.send(name, 'use', item=item)
            wait_count(session, name, item, count - 1)
            minimum = before + 1100 if stat == 'hunger' else min(
                before + (3 if stat == 'hp' else 10),
                session.players[name]['max' if stat == 'hp' else 'max_mp'])
            session.wait(lambda: session.players[name][stat] >= minimum, f'{name} {stat} effect did not apply')
            if stat != 'hunger':
                session.wait(lambda: session.states[name][stat] > before, f'{name} {stat} did not replicate')
            results['consumables'].append(dict(player=name, item=item, stat=stat, before=before,
                                               after=session.players[name][stat], consumed=1))
            time.sleep(0.8)
        wait_count(session, name, 257, bottles_before + 2)
    print('Food, healing and mana potions consumed exactly once on all clients', flush=True)


def saved_inventory(account, field):
    items = {}
    for slot in account[field][1:]:
        if slot['itemId']:
            key = str(slot['itemId'])
            items[key] = items.get(key, 0) + slot['count']
    return items


def main():
    args = arguments()
    with tempfile.TemporaryDirectory(prefix='oberin-gameplay-') as root:
        session = GameplaySession(args, Path(root).resolve())
        results = {'passed': False, 'classes': session.classes,
                   'fixture': 'ordinary created accounts positioned offline at a merchant and bank, with gold and mana potions, low hunger, health and mana'}
        try:
            try:
                session.boot()
                results['locations'] = session.locations
                check_ground(session, results)
                check_bank(session, results)
                check_merchant(session, results)
                check_consumables(session, results)
                final = {name: {key: session.players[name][key] for key in ('items', 'bank', 'gold', 'bank_gold')}
                         for name in ROLES}
            finally:
                session.close()
            for name in ROLES:
                account = json.loads((session.world / 'Accounts' / name).read_text())
                require(saved_inventory(account, 'inventory') == final[name]['items'], f'{name} saved inventory differs')
                require(saved_inventory(account, 'bank') == final[name]['bank'], f'{name} saved bank differs')
                for key, field in [('gold', 'inventory'), ('bank_gold', 'bank')]:
                    gold = account[field][0]['itemId'] * 256 + account[field][0]['count']
                    require(gold == final[name][key], f'{name} saved {key} differs')
            results['saved'] = final
            print('All three saved accounts preserve final inventory, bank and gold', flush=True)
            for command in session.cmd.values():
                command.unlink(missing_ok=True)
            session.processes.clear()
            session.readers.clear()
            session.states.clear()
            try:
                session.start(SERVER)
                session.wait(lambda: SERVER in session.states, 'server restart', 45)
                for name in ROLES:
                    session.start(name)
                session.wait(lambda: set(session.players) == set(ROLES) and all(
                    session.states.get(n, {}).get('world_ready') and
                    session.states[n].get('items') == session.players[n]['items'] == final[n]['items'] and
                    session.states[n].get('gold') == session.players[n]['gold'] == final[n]['gold'] and
                    session.players[n]['bank'] == final[n]['bank'] and
                    session.players[n]['bank_gold'] == final[n]['bank_gold']
                    for n in ROLES), 'restart preserved inventories, banks and gold', 60)
                session.send('Winoak', 'inspect', what='bank')
                session.wait(lambda: session.states['Winoak']['bank'] == final['Winoak']['bank'] and
                             session.states['Winoak']['bank_gold'] == final['Winoak']['bank_gold'],
                             'bank view after server restart')
                results['rejoined'] = list(ROLES)
            finally:
                session.close()
            results['passed'] = True
            print('All three clients rejoined after server restart with matching possessions', flush=True)
        except Exception as exc:
            results['error'] = type(exc).__name__
            if isinstance(exc, (RuntimeError, TimeoutError)):
                results['detail'] = str(exc)
            raise
        finally:
            if args.report:
                args.report.parent.mkdir(parents=True, exist_ok=True)
                args.report.write_text(json.dumps(dict(results, events=session.events), indent=2) + '\n')


if __name__ == '__main__':
    main()
