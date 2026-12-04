"""Two checksummed slots. ACK only after a verified durable write.
No flash writes for heartbeats; bounded queue (64 events) applies backpressure.
"""
import json
import os
from protocol import crc16

class Journal:
    def __init__(self, prefix="events"):
        self.prefix = prefix
        self.generation = -1
        self.state = {"epoch":"", "lastSeq":0, "lastUptime":0, "queue":[]}
        for index in (0,1):
            try:
                with open(prefix+str(index)+".json") as f:
                    envelope=json.load(f)
                payload=envelope["payload"]
                if crc16(payload.encode()) != envelope["crc"]:
                    continue
                record=json.loads(payload)
                if record["generation"] > self.generation:
                    self.generation=record["generation"]
                    self.state=record["state"]
            except (OSError, ValueError, KeyError):
                pass

    def save(self, state):
        generation=self.generation+1
        payload=json.dumps({"generation":generation,"state":state})
        envelope=json.dumps({"payload":payload,"crc":crc16(payload.encode())})
        path=self.prefix+str(generation%2)+".json"
        with open(path,"w") as f:
            f.write(envelope)
        if hasattr(os,"sync"):
            os.sync()
        with open(path) as f:
            if f.read() != envelope:
                raise OSError("Flash verification failed")
        self.state=state
        self.generation=generation

    def accept(self, event):
        seq=event["seq"]
        old=self.state
        if not old["epoch"]:
            raise ValueError("Set a session before accepting events")
        if seq <= old["lastSeq"]:
            return True
        if len(old["queue"]) >= 64:
            return False
        state=dict(old)
        item=dict(event)
        item["id"]=state["epoch"]+"_"+str(seq)
        state["queue"]=old["queue"]+[item]
        state["lastSeq"]=seq
        state["lastUptime"]=event["uptimeMs"]
        self.save(state)
        return True

    def begin_session(self, epoch):
        # Keep unsent events from the previous FPGA boot, with their original IDs.
        if self.state["epoch"] == epoch:
            return
        state=dict(self.state)
        state["epoch"]=epoch
        state["lastSeq"]=0
        state["lastUptime"]=0
        self.save(state)

    def pop(self):
        state=dict(self.state)
        state["queue"]=state["queue"][1:]
        self.save(state)
