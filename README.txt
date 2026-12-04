CHESS SYNTH (VST3) - how to build it in the cloud and use it in FL Studio

1. Create a free account at https://github.com and click "New repository"
   (name it chess-synth, set it to Private or Public, click Create).
2. On the new repo page click "uploading an existing file", then drag in
   EVERYTHING from this unzipped folder (CMakeLists.txt, Source, .github).
   Make sure the .github folder comes along. Click "Commit changes".
3. Click the "Actions" tab. A run called "Build VST3" starts automatically
   (takes about 5-10 minutes the first time).
4. When it shows a green check, open the run and download "ChessSynth-VST3"
   from the Artifacts section at the bottom. Unzip it.
5. Copy the folder "Chess Synth.vst3" into:
      C:\Program Files\Common Files\VST3
6. In FL Studio: Options > Manage plugins > Find installed plugins.
   Then add "Chess Synth" from the plugin database (it's an instrument).

If the build shows a red X, open the failed step and send me the error text.
