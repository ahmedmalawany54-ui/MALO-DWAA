// Quick test: run the compiled WebAssembly module from Node.js
const fs = require('fs');
const createPharmaModule = require('../build/pharmagraph.js');

(async () => {
  const M = await createPharmaModule();

  // Helper: call a C++ function that takes/returns text
  const call = (name, ret, types, args) => M.ccall(name, ret, types, args);

  // 1) Load the dataset
  const text = fs.readFileSync('data/drugs.json', 'utf8');
  console.log('init (1 = ok):', call('pg_init', 'number', ['string'], [text]));

  // 2) Dataset info
  const info = JSON.parse(call('pg_info', 'string', [], []));
  console.log('drugs:', info.drugCount, '| interactions:', info.interactionCount);

  // 3) Autocomplete (Franco)
  const ac = JSON.parse(call('pg_autocomplete', 'string', ['string', 'number'], ['bna', 5]));
  console.log('autocomplete "bna":', ac.map(x => x.name));

  // 4) Check drugs (Franco + English + brand)
  const names = JSON.stringify(['warfarin', 'aspirin', 'bnadol']);
  const r = JSON.parse(call('pg_check', 'string', ['string'], [names]));
  console.log('ok:', r.ok);
  console.log('warnings:', r.warnings.map(w => w.severity + ': ' + w.drugA.name + ' + ' + w.drugB.name));
  console.log('no-interaction pairs:', r.noInteraction.length);
})();