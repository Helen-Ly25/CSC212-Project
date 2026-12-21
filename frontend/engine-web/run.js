// Executed in a dedicated, short-lived Web Worker. Only synthetic numeric
// filenames enter MEMFS. The original labels are reapplied after C++ exits.
self.onmessage = async ({ data: { files, threshold, baseline, labels } }) => {
  try {
    let output = ''
    const module = await createDuplex({
      print: (line) => {
        output += line
      },
      printErr: console.warn,
    })
    module.FS.mkdir('/texts')
    for (let i = 0; i < files.length; ++i) {
      module.FS.writeFile(
        '/texts/' + String(i).padStart(6, '0') + '.txt',
        new Uint8Array(await files[i].arrayBuffer()),
      )
      if (i % 50 === 0 || i + 1 === files.length) self.postMessage({ loaded: i + 1 })
    }
    const code = module.callMain(['/texts', String(threshold), '', baseline ? '1' : '0'])
    if (code) throw Error('C++ ' + code)
    const result = JSON.parse(output)
    for (const row of result.files) {
      const original = files[parseInt(row[0], 10)]
      row[0] = labels?.[parseInt(row[0], 10)] || original.webkitRelativePath || original.name
    }
    self.postMessage({ result: { ...result, label: 'Local selection · WebAssembly' } })
  } catch (error) {
    console.warn(error.message)
    self.postMessage({
      error: 'Could not finish the in-memory scan. Try fewer files.',
    })
  }
}
