# Google Apps Script

`Code.gs` (v1.1.0) receives the audio from the pendant, sends it to OpenAI for speech to text,
sorts the text into notes, saves them to your Drive folder and sends a summary to Telegram.

Setup is in the main guide, step 2. In short: paste the file into a new Apps Script project, add the Script Properties
listed at the top of the file, run `checkSetup` and `setupTriggers`, then deploy it as a web app.
No keys live in this file: they stay in Script Properties in your own Google account.
The audio is not kept after it becomes text, unless you set `KEEP_AUDIO` to `true`.
