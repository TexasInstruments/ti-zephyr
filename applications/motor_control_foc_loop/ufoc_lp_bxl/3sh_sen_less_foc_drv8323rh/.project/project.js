
function getExampleProperties(device) {
    return require(`./project_${device}`).getExampleProperties()
}

module.exports = {
    getExampleProperties
}