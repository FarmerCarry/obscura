def can_build(env, platform):
    return (env.editor_build or env.authoring_build) and env["rendering_device"]


def configure(env):
    pass
