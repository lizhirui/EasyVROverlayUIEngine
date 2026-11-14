from demo.demo_scene import demo_scene
from demo.scene import set_up_scene
from easyvr.application import run, set_session_name

def run_demo():
    set_session_name("demo_python")
    demo = demo_scene()
    set_up_scene(demo)
    run("demo_python")

if __name__ == "__main__":
    run_demo()