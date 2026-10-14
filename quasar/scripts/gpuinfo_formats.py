def collect_formats(registry):
    formats = {}

    def accepts_vulkan(node):
        return 'vulkan' in node.get('api', 'vulkan').split(',')

    def add(node, extension_number=None):
        if not accepts_vulkan(node) or node.get('alias') or node.get('name') == 'VK_FORMAT_MAX_ENUM':
            return
        if node.get('value') is not None:
            number = int(node.get('value'), 0)
        elif node.get('offset') is not None:
            number = 1000000000 + (int(node.get('extnumber') or extension_number) - 1) * 1000 + int(node.get('offset'))
            if node.get('dir') == '-':
                number = -number
        else:
            return
        formats[number] = node.get('name')

    for node in registry.findall('./enums[@name="VkFormat"]/enum'):
        add(node)
    for feature in registry.findall('./feature'):
        if accepts_vulkan(feature):
            for requirement in feature.findall('./require'):
                if accepts_vulkan(requirement):
                    for node in requirement.findall('./enum[@extends="VkFormat"]'):
                        add(node)
    for extension in registry.findall('./extensions/extension'):
        if ('vulkan' not in extension.get('supported', '').split(',') or extension.get('protect') or
                extension.get('provisional') == 'true' or extension.get('platform') not in (None, 'android')):
            continue
        for requirement in extension.findall('./require'):
            if accepts_vulkan(requirement):
                for node in requirement.findall('./enum[@extends="VkFormat"]'):
                    add(node, extension.get('number'))
    return formats
