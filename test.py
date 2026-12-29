import requests
import os
from dotenv import load_dotenv

if __name__ == "__main__":
    load_dotenv()
    station = os.getenv('STATION')
    directions = os.getenv("DIRECTIONS").split('&')
    response = requests.get("https://infranode.dev/api/v1/live/frankfurt-am-main/departures?station=" + station)
    print(response.json())
    timetable = []
    for depature in response.json()["data"]["payload"]["departures"]:
        for direction in directions:
            if depature["direction"] and direction in depature["direction"]:
                depatureEntry = {
                "line": depature.get("line", None),
                "remainingTime": depature.get("in_minutes", "-1"),
                "direction": depature.get("direction")
                }
                timetable.append(depatureEntry)
                break
    print(timetable)