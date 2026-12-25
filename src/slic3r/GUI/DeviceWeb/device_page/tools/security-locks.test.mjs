// Run with node --test tools/security-locks.test.mjs. No install or network required.
import { strict as assert } from 'node:assert'
import { readFileSync } from 'node:fs'
import { test } from 'node:test'

function check(packages, floors) {
  for (const [name, floor] of Object.entries(floors)) {
    const versions = packages.filter(([key]) => key === name).map(([, version]) => version)
    assert.ok(versions.length, 'Missing lock entry for ' + name)
    for (const version of versions) {
      assert.match(version, /^\d+\.\d+\.\d+$/)
      const [major, minor, patch] = version.split('.').map(Number)
      const [a, b, c] = floor.split('.').map(Number)
      assert.ok(major > a || (major === a && (minor > b || (minor === b && patch >= c))),
        name + '@' + version + ' is below ' + floor)
    }
  }
}

function pnpmPackages(relative) {
  const text = readFileSync(new URL(relative, import.meta.url), 'utf8')
  const section = text.split(/^packages:\s*$/m)[1]?.split(/^snapshots:\s*$/m)[0]
  assert.ok(section, 'Expected a pnpm v9 packages section')
  return Array.from(section.matchAll(/^  ([a-z0-9-]+)@([^:\s]+):/gm), m => [m[1], m[2]])
}

const shared = { 'cross-spawn': '7.1.1', 'js-yaml': '4.3.2' }
const device = { ...shared, zod: '4.6.6', vite: '6.4.6', undici: '7.30.1', postcss: '8.5.23' }

function checkDevice(entries) {
  check(entries, { ...device, rollup: '4.59.0' })
  if (entries.some(([name]) => name === 'tar')) check(entries, { tar: '8.0.2' })
}

test('device page pnpm security floors', () => checkDevice(pnpmPackages('../pnpm-lock.yaml')))
test('device page npm security floors', () => {
  const { packages } = JSON.parse(readFileSync(new URL('../package-lock.json', import.meta.url), 'utf8'))
  const entries = Object.entries(packages)
    .filter(([path]) => /(?:^|\/)node_modules\/[^/]+$/.test(path))
    .map(([path, pkg]) => [path.split('/').at(-1), pkg.version])
  checkDevice(entries)
  check(entries, { seroval: '1.6.8' })
})
test('web e2e pnpm security floors', () => {
  check(pnpmPackages('../../../../../../tests/web-e2e/pnpm-lock.yaml'), { ...shared, semver: '7.8.6' })
})
