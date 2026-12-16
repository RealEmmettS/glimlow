#!/usr/bin/env python3
"""Check release environments or provision credentials from a trusted local terminal."""
import argparse
from base64 import b64encode
from getpass import getpass
import json
from pathlib import Path
import re
import subprocess
import sys
from uuid import UUID

REPO = 'RealEmmettS/glimlow'
APPLE = 'apple-signing'
SITE = 'production'
requirements = {
    APPLE: (
        {'APPLE_TEAM_ID', 'APPLE_SIGNING_IDENTITY', 'APPLE_INSTALLER_SIGNING_IDENTITY'},
        {'APPLE_CERTIFICATE_P12_BASE64', 'APPLE_CERTIFICATE_PASSWORD',
         'APPLE_INSTALLER_CERTIFICATE_P12_BASE64', 'APPLE_INSTALLER_CERTIFICATE_PASSWORD',
         'APPLE_API_KEY_P8_BASE64', 'APPLE_API_KEY_ID', 'APPLE_API_ISSUER_ID'},
        {('tag', 'v*')}),
    SITE: ({'VERCEL_PROJECT_ID', 'VERCEL_ORG_ID'}, {'VERCEL_TOKEN'},
           {('branch', 'main'), ('tag', 'v*')})
}

def gh(*args, data=None):
    return subprocess.check_output(['gh', *args], input=data)

def inspect(env):
    api = f'repos/{REPO}/environments/{env}/'
    required, secrets, policies = requirements[env]
    actual = json.loads(gh('api', api+'deployment-branch-policies'))['branch_policies']
    if {(p['type'], p['name']) for p in actual} != policies:
        raise SystemExit(f'Unexpected deployment permissions on {env}. Review them before provisioning.')
    values = json.loads(gh('variable','list','-R',REPO,'--env',env,'--json','name,value'))
    variables = {v['name']:v['value'] for v in values if v['value']}
    if required - variables.keys():
        raise SystemExit(f'{env} is missing required variables: {sorted(required-variables.keys())}')
    present = json.loads(gh('secret','list','-R',REPO,'--env',env,'--json','name'))
    missing = secrets - {s['name'] for s in present}
    print(env, 'missing ' + ', '.join(sorted(missing)) if missing else 'all names configured')
    return variables, missing

def openssl(*args, data=None):
    return subprocess.check_output(['openssl', *args], input=data, stderr=subprocess.DEVNULL)

def read_identity(path, role, team):
    password = getpass(f'Developer ID {role} export password: ')
    if not password:
        raise SystemExit('Use password-protected exports.')
    # Parse the certificate and verify that its private key is included. No temporary files.
    args = ['pkcs12','-in',str(path),'-passin','stdin','-clcerts','-nodes']
    for flags in [[], ['-legacy']]:
        try:
            pair = openssl(*args,*flags,data=password.encode()+b'\n')
            break
        except subprocess.CalledProcessError:
            if flags:
                raise SystemExit(f'Cannot open the {role} export. Check the password and OpenSSL version.')
    try:
        public = openssl('x509','-noout','-pubkey',data=pair)
        if public != openssl('pkey','-pubout',data=pair):
            raise SystemExit('Certificate and private key do not match.')
        details = openssl('x509','-noout','-checkend','0','-subject','-nameopt','RFC2253',
                          '-fingerprint','-sha1',data=pair).decode()
    except subprocess.CalledProcessError:
        raise SystemExit(f'Expected a valid, unexpired {role} identity with its private key.')
    if f'CN=Developer ID {role}:' not in details or f'({team})' not in details:
        raise SystemExit(f'Wrong team or certificate type in {role} export.')
    fingerprint = re.search(r'(?i)fingerprint=([0-9a-f:]+)',details).group(1).replace(':','')
    return b64encode(path.read_bytes()), password.encode(), fingerprint

def provision(env, values):
    assert set(values)==requirements[env][1]
    for key, value in values.items():
        if not value: raise SystemExit(f'Empty {key}')
        gh('secret','set',key,'--env',env,'-R',REPO,data=value)
    inspect(env)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--apple',type=Path,nargs=3,metavar=('APPLICATION_P12','INSTALLER_P12','API_P8'))
    group.add_argument('--vercel',action='store_true')
    args = parser.parse_args()
    if not args.apple and not args.vercel:
        results = [inspect(env)[1] for env in requirements]
        return int(any(results))
    if not sys.stdin.isatty():
        raise SystemExit('Run provisioning from a local terminal.')
    if args.vercel:
        inspect(SITE)
        provision(SITE,{'VERCEL_TOKEN':getpass('Vercel token: ').strip().encode()})
        return
    variables,_ = inspect(APPLE)
    team = variables['APPLE_TEAM_ID']
    app,installer,api = args.apple
    for path in args.apple:
        if Path(__file__).resolve().parents[1] in path.resolve(strict=True).parents:
            raise SystemExit('Keep private keys outside this repository.')
    cert, pw, fingerprint = read_identity(app,'Application',team)
    pkg, pw2, _ = read_identity(installer,'Installer',team)
    key = api.read_bytes()
    try: openssl('pkey','-check','-noout','-passin','pass:',data=key)
    except subprocess.CalledProcessError: raise SystemExit('Invalid App Store Connect key.')
    kid = getpass('App Store Connect key ID: ').strip()
    if not re.fullmatch('[A-Z0-9]{10}',kid): raise SystemExit('Invalid key ID.')
    issuer = str(UUID(getpass('App Store Connect issuer ID: ').strip()))
    provision(APPLE, {
        'APPLE_CERTIFICATE_P12_BASE64':cert,'APPLE_CERTIFICATE_PASSWORD':pw,
        'APPLE_INSTALLER_CERTIFICATE_P12_BASE64':pkg,'APPLE_INSTALLER_CERTIFICATE_PASSWORD':pw2,
        'APPLE_API_KEY_P8_BASE64':b64encode(key),'APPLE_API_KEY_ID':kid.encode(),
        'APPLE_API_ISSUER_ID':issuer.encode()})
    if fingerprint != variables['APPLE_SIGNING_IDENTITY']:
        gh('variable','set','APPLE_SIGNING_IDENTITY','--body',fingerprint,'--env',APPLE,'-R',REPO)
    print('Signing configuration saved. The release workflow verifies signing and notarization.')

if __name__ == '__main__':
    sys.exit(main())
