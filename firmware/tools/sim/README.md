# Measuring scripts

These run many simulated Hails and print how well things work. Everything here is simulation, none of it says how real hardware behaves. Linux with g++ and Python 3.

First run `bash setup.sh`. It copies the scripts to `/tmp/w`. Then, from `/tmp/w`, with `F` as the path of the `firmware` folder:

| Command | Measures |
| --- | --- |
| `bash all.sh $F` | all tests, in parallel. Prints only failures and the last line of each |
| `bash run.sh NAME $F 24` | waking a sleeping friend |
| `bash relay.sh NAME $F` | texts through sleeping Hails in between |
| `bash soak.sh 24 12` | long random use, looks for lost texts |
| `bash pos.sh` | a text after some quiet minutes |
| `bash rest.sh $F`, `bash rcs.sh`, `bash rest2.sh` | the first text after a restart |
| `bash aft.sh` | the first text after a Hail's own standby |
| `bash chain.sh $F`, `bash loss.sh $F 4 .1` | texts over several Hails, with lost pieces |
| `bash grp.sh $F` | groups of people |
| `bash walk.sh NAME $F 20` | hunting groups that walk around |
| `bash meet.sh` | two strangers finding each other |

`bash mk2.sh base` and then `bash slr.sh sl_base` measure talking to a sleeping friend. The other `.cpp` files are built the same way as in the scripts. `setup-esp32-compiler.sh` and `build-firmware.sh` build the real ESP32 program without the Arduino app.

Small samples mislead. Compare hundreds of runs before you believe a change helped.
